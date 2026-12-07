#include <Arduino.h>
#include <WebServer.h>
#include <WiFi.h>

static constexpr int CAM_RX = 18;
static constexpr uint32_t CAM_BAUD = 115200;
static constexpr char AP_NAME[] = "FIRA-Vision";
static constexpr char AP_PASSWORD[] = "fira-view";

HardwareSerial CameraLink(2);
WebServer server(80);
static portMUX_TYPE resultMux = portMUX_INITIALIZER_UNLOCKED;
struct RaceData
{
    uint16_t left = 0, right = 0, dash = 0, center = 0, width = 0, height = 0;
    uint16_t trajectory[4] = {0, 0, 0, 0};
    uint8_t trajectoryMask = 0;
    uint8_t foundMask = 0;
    uint8_t lineState = 0;
    int16_t curve = 0;
    uint16_t confidence = 0;
    uint32_t frame = 0;
    uint32_t receivedAtMs = 0;
    bool valid = false;
};
static RaceData latest;
static uint32_t uartFrames, uartInvalid, uartRxBytes;
static uint8_t rxFrame[170];
static size_t rxUsed, rxExpected;
static uint32_t rxPartialAtMs;

static const char PAGE[] PROGMEM = R"HTML(<!doctype html><meta name="viewport" content="width=device-width,initial-scale=1"><title>FIRA-Vision · Corrida</title><style>body{font:16px system-ui;background:#101820;color:#eef;margin:2rem}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(140px,1fr));gap:1rem;max-width:760px}.card{background:#1c2b36;padding:1rem;border-radius:10px}.value{font-size:2rem;color:#52e0a0}canvas{display:block;width:min(100%,760px);height:auto;background:#081018;margin-top:1rem;border-radius:10px}small{display:block;margin-top:1rem;color:#b8c6d0}#state{font-size:1.25rem;font-weight:700}</style><h1>FIRA-Vision</h1><h2>Modo Corrida</h2><main><div class="card">Borda esquerda<div id="l" class="value">—</div></div><div class="card">Linha tracejada<div id="d" class="value">—</div></div><div class="card">Borda direita<div id="r" class="value">—</div></div><div class="card">Trajetória central<div id="c" class="value">—</div></div><div class="card">Curvatura estimada<div id="k" class="value">—</div></div></main><p id="state">Aguardando dados da câmera…</p><canvas id="track" width="320" height="180"></canvas><small id="s">Iniciando diagnóstico…</small><script>const el=id=>document.getElementById(id),cv=el('track'),cx=cv.getContext('2d'),labels={0:'Quadro recebido; nenhuma linha estável',1:'PISTA COMPLETA — 3 linhas',2:'Borda esquerda + centro — corrigir para a direita',3:'Centro + borda direita — corrigir para a esquerda',4:'Duas bordas detectadas; tracejada ausente',5:'Só borda esquerda — corrigir para a direita',6:'Só borda direita — corrigir para a esquerda'};function draw(d){cx.clearRect(0,0,320,180);cx.strokeStyle='#294253';cx.setLineDash([5,5]);cx.beginPath();cx.moveTo(d.width/2,0);cx.lineTo(d.width/2,180);cx.stroke();cx.setLineDash([]);cx.strokeStyle='#52e0a0';cx.lineWidth=4;cx.beginPath();let started=false;for(let i=0;i<4;i++)if(d.mask&(1<<i)){const x=d.tx[i]*320/d.width,y=(33+i*16)*180/100;if(!started){cx.moveTo(x,y);started=true}else cx.lineTo(x,y)}cx.stroke()}async function tick(){try{const response=await fetch('/race?'+Date.now(),{cache:'no-store'}),d=await response.json();el('l').textContent=d.fresh&&d.haveLeft?d.left+' px':'—';el('d').textContent=d.fresh&&d.haveDash?d.dash+' px':'—';el('r').textContent=d.fresh&&d.haveRight?d.right+' px':'—';el('c').textContent=d.fresh&&d.haveCenter?d.center+' px':'—';el('k').textContent=d.fresh&&d.haveCenter?((d.curve>0?'+':'')+d.curve+' px'):'—';el('state').textContent=d.fresh?(labels[d.state]||'Dados recebidos'):(d.frames?'Sem quadro UART recente':'Sem quadros UART da câmera');el('s').textContent=`UART: ${d.frames} quadros · ${d.invalid} inválidos · RX ${d.rxBytes} bytes · idade ${d.age} ms`;if(d.fresh&&d.width&&d.height)draw(d)}catch(e){el('state').textContent='Site sem resposta'}setTimeout(tick,200)}tick();</script>)HTML";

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

static bool decodeFrame(const uint8_t *frame, size_t frameSize)
{
    if(frameSize < 20U || frame[2] != 1U || frame[3] != 0x82U)
        return false;
    const uint16_t payloadSize = u16(frame + 6U);
    if(payloadSize < 10U || payloadSize > 160U || frameSize != 10U + payloadSize ||
       u16(frame + 8U + payloadSize) != crc16(frame + 2U, 6U + payloadSize))
        return false;

    const uint8_t *payload = frame + 8U;
    const uint8_t count = payload[5];
    if(payload[4] != 6U || count > 8U || payloadSize != 10U + (uint16_t)count * 16U)
        return false;

    RaceData next;
    bool haveLeft = false, haveRight = false, haveDash = false, haveCenter = false;
    next.frame = u32(payload);
    next.width = u16(payload + 6U);
    next.height = u16(payload + 8U);
    for(uint8_t i = 0; i < count; ++i)
    {
        const uint8_t *item = payload + 10U + (size_t)i * 16U;
        const uint16_t id = u16(item + 2U);
        if(id == 1U) { next.left = u16(item + 4U); haveLeft = true; }
        else if(id == 2U) { next.right = u16(item + 4U); haveRight = true; }
        else if(id == 3U) { next.dash = u16(item + 4U); haveDash = true; }
        else if(id == 4U)
        {
            next.center = u16(item + 4U);
            next.curve = (int16_t)u16(item + 14U);
            next.confidence = u16(item + 12U);
            next.lineState = item[1];
            haveCenter = next.lineState >= 1U && next.lineState <= 4U;
        }
        else if(id >= 5U && id <= 8U)
        {
            const uint8_t point = (uint8_t)(id - 5U);
            next.trajectory[point] = u16(item + 4U);
            next.trajectoryMask |= (uint8_t)(1U << point);
        }
    }
    next.foundMask = (haveLeft ? 1U : 0U) | (haveDash ? 2U : 0U) | (haveRight ? 4U : 0U);
    next.valid = haveCenter && next.lineState != 0U;
    next.receivedAtMs = millis();
    portENTER_CRITICAL(&resultMux);
    latest = next;
    uartFrames++;
    portEXIT_CRITICAL(&resultMux);
    return true;
}

static void receiveStream()
{
    if(rxUsed && (uint32_t)(millis() - rxPartialAtMs) > 250U)
    {
        rxUsed = rxExpected = 0U;
        portENTER_CRITICAL(&resultMux); uartInvalid++; portEXIT_CRITICAL(&resultMux);
    }

    while(CameraLink.available())
    {
        const uint8_t byte = (uint8_t)CameraLink.read();
        portENTER_CRITICAL(&resultMux); uartRxBytes++; portEXIT_CRITICAL(&resultMux);
        if(rxUsed == 0U)
        {
            if(byte == 'H') { rxFrame[rxUsed++] = byte; rxPartialAtMs = millis(); }
            continue;
        }
        if(rxUsed == 1U && byte != 'K')
        {
            rxUsed = 0U;
            if(byte == 'H') { rxFrame[rxUsed++] = byte; rxPartialAtMs = millis(); }
            continue;
        }
        rxFrame[rxUsed++] = byte;
        if(rxUsed == 8U)
        {
            const uint16_t payloadSize = u16(rxFrame + 6U);
            if(payloadSize < 10U || payloadSize > 160U)
            {
                rxUsed = rxExpected = 0U;
                portENTER_CRITICAL(&resultMux); uartInvalid++; portEXIT_CRITICAL(&resultMux);
                continue;
            }
            rxExpected = 10U + payloadSize;
        }
        if(rxExpected && rxUsed == rxExpected)
        {
            if(!decodeFrame(rxFrame, rxUsed))
            {
                portENTER_CRITICAL(&resultMux); uartInvalid++; portEXIT_CRITICAL(&resultMux);
            }
            rxUsed = rxExpected = 0U;
        }
        else if(rxUsed >= sizeof(rxFrame))
        {
            rxUsed = rxExpected = 0U;
            portENTER_CRITICAL(&resultMux); uartInvalid++; portEXIT_CRITICAL(&resultMux);
        }
    }
}

static void rootPage() { server.send_P(200, "text/html; charset=utf-8", PAGE); }
static void raceJson()
{
    RaceData data;
    uint32_t frames, invalid, rxBytes;
    portENTER_CRITICAL(&resultMux);
    data = latest; frames = uartFrames; invalid = uartInvalid; rxBytes = uartRxBytes;
    portEXIT_CRITICAL(&resultMux);
    const uint32_t age = data.receivedAtMs ? millis() - data.receivedAtMs : 0xffffffffUL;
    const bool fresh = data.receivedAtMs && age < 1000U;
    if(!fresh) { data.foundMask = 0U; data.lineState = 0U; data.valid = false; }
    char json[400];
    snprintf(json, sizeof(json), "{\"fresh\":%s,\"valid\":%s,\"left\":%u,\"dash\":%u,\"right\":%u,\"center\":%u,\"curve\":%d,\"confidence\":%u,\"frame\":%lu,\"width\":%u,\"height\":%u,\"tx\":[%u,%u,%u,%u],\"mask\":%u,\"state\":%u,\"haveLeft\":%s,\"haveDash\":%s,\"haveRight\":%s,\"haveCenter\":%s,\"frames\":%lu,\"invalid\":%lu,\"rxBytes\":%lu,\"age\":%lu}",
        fresh ? "true" : "false", data.valid ? "true" : "false", data.left, data.dash, data.right, data.center, data.curve,
        (unsigned)(data.confidence / 10U), (unsigned long)data.frame, data.width, data.height,
        data.trajectory[0], data.trajectory[1], data.trajectory[2], data.trajectory[3], data.trajectoryMask,
        data.lineState, data.foundMask & 1U ? "true" : "false", data.foundMask & 2U ? "true" : "false",
        data.foundMask & 4U ? "true" : "false", data.valid ? "true" : "false",
        (unsigned long)frames, (unsigned long)invalid, (unsigned long)rxBytes, (unsigned long)age);
    server.send(200, "application/json", json);
}

static void uartReceiverTask(void *)
{
    for(;;)
    {
        receiveStream();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void setup()
{
    Serial.begin(115200);
    CameraLink.begin(CAM_BAUD, SERIAL_8N1, CAM_RX, -1);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(AP_NAME, AP_PASSWORD);
    server.on("/", HTTP_GET, rootPage);
    server.on("/race", HTTP_GET, raceJson);
    server.begin();
    xTaskCreatePinnedToCore(uartReceiverTask, "camera-link", 4096, nullptr, 2, nullptr, 0);
}

void loop() { server.handleClient(); }
