#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

static constexpr int CAM_RX = 18;
static constexpr int CAM_TX = 17;
static constexpr uint32_t CAM_BAUD = 115200;
static constexpr char AP_NAME[] = "FIRA-Vision";
static constexpr char AP_PASSWORD[] = "fira-view";

HardwareSerial CameraLink(2);
WebServer server(80);
static portMUX_TYPE resultMux = portMUX_INITIALIZER_UNLOCKED;
struct RaceData
{
    uint16_t left = 0, right = 0, center = 0, width = 0, height = 0;
    uint16_t trajectory[4] = {0, 0, 0, 0};
    uint8_t trajectoryMask = 0;
    int16_t curve = 0;
    uint16_t confidence = 0;
    uint32_t frame = 0;
    uint32_t receivedAtMs = 0;
    bool valid = false;
};
static RaceData latest;
static uint16_t sequenceNumber = 1;

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>FIRA-Vision · Corrida</title><style>body{font:16px system-ui;background:#101820;color:#eef;margin:2rem}main{display:grid;grid-template-columns:repeat(2,minmax(140px,1fr));gap:1rem;max-width:680px}.card{background:#1c2b36;padding:1rem;border-radius:10px}.value{font-size:2rem;color:#52e0a0}canvas{display:block;width:min(100%,680px);height:auto;background:#081018;margin-top:1rem;border-radius:10px}small{display:block;margin-top:1rem;color:#b8c6d0}</style><h1>FIRA-Vision</h1><h2>Modo Corrida</h2><main><div class="card">Linha esquerda<div id="l" class="value">—</div></div><div class="card">Linha direita<div id="r" class="value">—</div></div><div class="card">Trajetória central<div id="c" class="value">—</div></div><div class="card">Curvatura estimada<div id="k" class="value">—</div></div></main><canvas id="track" width="320" height="180"></canvas><small id="s">Aguardando resultados da câmera…</small><script>const el=id=>document.getElementById(id),cv=el('track'),cx=cv.getContext('2d');function draw(d){cx.clearRect(0,0,320,180);cx.strokeStyle='#294253';cx.setLineDash([5,5]);cx.beginPath();cx.moveTo(d.width/2,0);cx.lineTo(d.width/2,180);cx.stroke();cx.setLineDash([]);cx.strokeStyle='#52e0a0';cx.lineWidth=4;cx.beginPath();let started=false;for(let i=0;i<4;i++)if(d.mask&(1<<i)){const x=d.tx[i]*320/d.width,y=(33+i*16)*180/100;if(!started){cx.moveTo(x,y);started=true}else cx.lineTo(x,y)}cx.stroke()}async function tick(){try{const response=await fetch('/race?'+Date.now(),{cache:'no-store'}),d=await response.json();if(d.valid){el('l').textContent=d.left+' px';el('r').textContent=d.right+' px';el('c').textContent=d.center+' px';el('k').textContent=(d.curve>0?'+':'')+d.curve+' px';el('s').textContent=`Quadro ${d.frame} · confiança ${d.confidence}% · ${d.width}×${d.height}`;draw(d)}else{el('s').textContent='Aguardando detecção consistente das duas bordas…'}}catch(e){el('s').textContent='Sem resposta da câmera'}setTimeout(tick,200)}tick();</script>)HTML";

static uint16_t crc16(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xffff;
    for(size_t i = 0; i < len; ++i)
    {
        crc ^= (uint16_t)data[i] << 8;
        for(uint8_t b = 0; b < 8; ++b)
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

static uint16_t u16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static bool exchangeResults()
{
    uint8_t request[10] = {'H','K',1,2,0,0,0,0,0,0};
    const uint16_t seq = sequenceNumber++;
    request[4] = seq & 0xff; request[5] = seq >> 8;
    const uint16_t reqCrc = crc16(request + 2, 6);
    request[8] = reqCrc & 0xff; request[9] = reqCrc >> 8;
    while(CameraLink.available()) CameraLink.read();
    CameraLink.write(request, sizeof(request));
    CameraLink.flush();

    uint8_t frame[170];
    size_t used = 0;
    const uint32_t deadline = millis() + 100;
    while((int32_t)(deadline - millis()) > 0 && used < sizeof(frame))
    {
        if(!CameraLink.available()) { delay(1); continue; }
        const uint8_t byte = (uint8_t)CameraLink.read();
        if(used == 0 && byte != 'H') continue;
        if(used == 1 && byte != 'K')
        {
            used = 0;
            if(byte == 'H') frame[used++] = byte;
            continue;
        }
        frame[used++] = byte;
        if(used >= 8)
        {
            const uint16_t n = u16(frame + 6);
            if(n > 160) return false;
            const size_t expected = 10U + n;
            if(expected > sizeof(frame)) return false;
            if(used == expected)
            {
                if(frame[2] != 1 || frame[3] != 0x82 || u16(frame + 4) != seq ||
                   u16(frame + 8 + n) != crc16(frame + 2, 6U + n) || n < 10)
                    return false;
                const uint8_t *p = frame + 8;
                const uint8_t count = p[5];
                if(p[4] != 6 || count > 8 || n != 10U + (uint16_t)count * 16U)
                    return false;
                RaceData next;
                bool haveLeft = false, haveRight = false, haveCenter = false, haveCurve = false;
                next.frame = u32(p);
                next.width = u16(p + 6); next.height = u16(p + 8);
                for(uint8_t i = 0; i < count; ++i)
                {
                    const uint8_t *item = p + 10U + (size_t)i * 16U;
                    const uint16_t id = u16(item + 2);
                    if(id == 1) { next.left = u16(item + 4); haveLeft = true; }
                    else if(id == 2) { next.right = u16(item + 4); haveRight = true; }
                    else if(id == 3) { next.center = u16(item + 4); haveCenter = true; }
                    else if(id == 4) { next.curve = (int16_t)u16(item + 14); next.confidence = u16(item + 12); haveCurve = true; }
                    else if(id >= 5 && id <= 8)
                    {
                        const uint8_t point = (uint8_t)(id - 5);
                        next.trajectory[point] = u16(item + 4);
                        next.trajectoryMask |= (uint8_t)(1U << point);
                    }
                }
                next.valid = haveLeft && haveRight && haveCenter && haveCurve &&
                    next.right > next.left && next.center > next.left && next.center < next.right;
                next.receivedAtMs = millis();
                portENTER_CRITICAL(&resultMux); latest = next; portEXIT_CRITICAL(&resultMux);
                return true;
            }
        }
    }
    return false;
}

static void rootPage() { server.send_P(200, "text/html; charset=utf-8", PAGE); }
static void raceJson()
{
    RaceData data;
    portENTER_CRITICAL(&resultMux); data = latest; portEXIT_CRITICAL(&resultMux);
    data.valid = data.valid && (uint32_t)(millis() - data.receivedAtMs) < 1000U;
    char json[256];
    snprintf(json, sizeof(json), "{\"valid\":%s,\"left\":%u,\"right\":%u,\"center\":%u,\"curve\":%d,\"confidence\":%u,\"frame\":%lu,\"width\":%u,\"height\":%u,\"tx\":[%u,%u,%u,%u],\"mask\":%u}",
        data.valid ? "true" : "false", data.left, data.right, data.center, data.curve,
        (unsigned)(data.confidence / 10U), (unsigned long)data.frame, data.width, data.height,
        data.trajectory[0], data.trajectory[1], data.trajectory[2], data.trajectory[3], data.trajectoryMask);
    server.send(200, "application/json", json);
}

static void uartReceiverTask(void *)
{
    for(;;)
    {
        (void)exchangeResults();
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void setup()
{
    Serial.begin(115200);
    CameraLink.begin(CAM_BAUD, SERIAL_8N1, CAM_RX, CAM_TX);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_NAME, AP_PASSWORD);
    server.on("/", HTTP_GET, rootPage);
    server.on("/race", HTTP_GET, raceJson);
    server.begin();
    xTaskCreatePinnedToCore(uartReceiverTask, "camera-link", 4096, nullptr, 2, nullptr, 0);
}

void loop() { server.handleClient(); }
