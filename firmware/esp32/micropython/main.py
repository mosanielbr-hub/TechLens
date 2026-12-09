# TechLens ESP32-S3 — servidor web MicroPython
# HUSKYLENS/K210 processa a visão; este firmware recebe somente telemetria UART.

import json
import network
import machine
import socket
import time

CAM_RX = 18
CAM_BAUD = 115200
AP_NAME = "TechLens"
AP_PASSWORD = "fira-view"
HTTP_PORT = 80
FRAME_TIMEOUT_MS = 250
DATA_FRESH_MS = 1000

PAGE = """<!doctype html>
<html lang="pt-BR"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#090711"><title>TechLens</title>
<style>
:root{color-scheme:dark;--bg:#090711;--panel:#11101A;--p:#A855F7;--l:#C084FC;--d:#6D28D9;--t:#F5F3FF;--m:#AAA2BC;--line:#39264C;--bright:1}
*{box-sizing:border-box}body{margin:0;background:radial-gradient(ellipse at 50% -20%,#32134d,transparent 50%),var(--bg);color:var(--t);font:15px system-ui,Arial;filter:brightness(var(--bright))}
button,input,select{font:inherit}.wrap{max-width:1120px;width:calc(100% - 30px);margin:auto;padding:22px 0}
header{display:flex;justify-content:space-between;align-items:center;border-bottom:2px solid var(--p);padding:0 4px 16px;margin-bottom:18px}.brand{display:flex;align-items:center;gap:12px;font-size:clamp(1.4rem,4vw,2rem);font-weight:950;letter-spacing:.06em}.brand b{color:var(--p)}.mark{width:44px;height:44px;border:2px solid var(--p);border-radius:13px;display:grid;place-items:center;color:var(--l);font-size:25px}.tag{text-align:right;color:var(--m);font-size:.7rem;letter-spacing:.12em}.tag strong{display:block;color:var(--t);font-size:.88rem}
.top{display:flex;justify-content:space-between;gap:10px;margin:0 2px 15px;color:var(--m);font-size:.75rem;letter-spacing:.1em}.pill{border:1px solid var(--d);border-radius:20px;padding:6px 10px;color:var(--l)}
.view{display:none}.view.active{display:block}.panel{background:linear-gradient(145deg,#171321,var(--panel));border:1px solid var(--p);border-radius:15px;overflow:hidden;box-shadow:0 10px 28px #0005}.ph{padding:13px 16px;border-bottom:1px solid var(--line);display:flex;justify-content:space-between;font-weight:850;letter-spacing:.06em}.ph span:last-child{color:var(--l);font-size:.75rem}
.hero{text-align:center;padding:25px;margin-bottom:14px}.hero strong{color:var(--l);font-size:clamp(1.2rem,3vw,1.8rem);letter-spacing:.08em}.hero p{color:var(--m);margin:7px 0 0}
.modes{display:grid;grid-template-columns:repeat(4,minmax(0,1fr));gap:12px}.mode{min-height:160px;background:#0e0b16;border:1px solid #60417c;border-radius:13px;color:var(--t);display:flex;flex-direction:column;align-items:center;justify-content:center;gap:10px}.mode:hover,.mode.sel{border:2px solid var(--l);background:linear-gradient(145deg,#39165d,#171020);box-shadow:0 0 22px #A855F733}.ico{font-size:2.2rem;color:var(--l)}.mode strong{font-size:.9rem}.mode small{color:var(--m);font-size:.7rem}
.race{display:grid;grid-template-columns:minmax(0,1.4fr) minmax(260px,.9fr);gap:12px}.pad{padding:13px}.track{display:block;width:100%;height:auto;aspect-ratio:16/9;background:#0b0911;border:1px solid #70449a;border-radius:9px}.state{text-align:center;color:var(--l);font-weight:850;padding:12px;border:1px solid var(--d);border-radius:10px;margin-top:10px}
.metrics{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:8px;padding:12px}.metric{padding:11px;background:#0c0a12;border:1px solid var(--line);border-radius:9px;min-width:0}.metric label{display:block;color:var(--m);font-size:.7rem;text-transform:uppercase}.metric strong{display:block;color:var(--l);font-size:1.35rem;margin-top:4px;overflow-wrap:anywhere}
.settings{padding:14px;display:grid;gap:10px}.setting{display:flex;align-items:center;justify-content:space-between;gap:14px;padding:13px;background:#0c0a12;border:1px solid var(--line);border-radius:10px}.setting small{display:block;color:var(--m);margin-top:3px}.setting input{accent-color:var(--p);width:min(240px,40vw)}select{background:#171020;color:var(--t);border:1px solid var(--d);border-radius:8px;padding:8px}
.info{padding:16px;color:var(--m);line-height:1.7}.info b{color:var(--l)}
.nav{display:flex;justify-content:space-between;align-items:center;gap:10px;padding:10px;margin-top:14px;background:#100d18;border:1px solid var(--line);border-radius:11px}.nav button{background:#171020;border:1px solid var(--d);color:var(--l);border-radius:8px;padding:9px 13px;font-weight:750}.nav .primary{background:linear-gradient(100deg,var(--d),var(--p));color:white}.hint{font-size:.7rem;color:var(--m);text-align:center}
footer{text-align:center;color:#8e849e;font-size:.7rem;margin-top:14px;line-height:1.6}
@media(max-width:740px){.modes{grid-template-columns:repeat(2,1fr)}.race{grid-template-columns:1fr}.tag{display:none}}@media(max-width:400px){.wrap{width:calc(100% - 18px);padding-top:13px}.mode{min-height:130px}.hint{display:none}}
</style></head><body><div class="wrap">
<header><div class="brand"><div class="mark">⌖</div><div>TECH<b>LENS</b></div></div><div class="tag"><strong>FIRMWARE PARA CÂMERA EMBARCADA</strong>VISÃO · DETECÇÃO · RASTREAMENTO</div></header>
<div class="top"><span id="crumb">PAINEL PRINCIPAL / MODOS</span><span class="pill" id="conn">INICIALIZANDO UART</span></div>
<section class="view active" id="home"><div class="panel hero"><strong>VISÃO ATIVA</strong><p>Selecione uma área do sistema TechLens</p></div><div class="modes">
<button class="mode sel" data-go="race"><span class="ico">╱╲</span><strong>CORRIDA</strong><small>Pista e telemetria ao vivo</small></button>
<button class="mode" data-go="sensors"><span class="ico">◎</span><strong>TELEMETRIA</strong><small>Leituras e sensores</small></button>
<button class="mode" data-go="system"><span class="ico">▣</span><strong>SISTEMA</strong><small>Conexão e diagnóstico</small></button>
<button class="mode" data-go="settings"><span class="ico">⚙</span><strong>CONFIGURAÇÕES</strong><small>Ajustes da interface</small></button></div></section>
<section class="view" id="race"><div class="panel"><div class="ph"><span>TECHLENS　|　CORRIDA</span><span>UART · 115200</span></div><div class="pad"><canvas id="track" class="track" width="640" height="360"></canvas><div id="state" class="state">AGUARDANDO DADOS DA PISTA</div></div></div>
<div class="race" style="margin-top:12px"><div class="panel"><div class="ph"><span>LEITURAS DA PISTA</span><span>PIXELS</span></div><div class="metrics">
<div class="metric"><label>Borda esquerda</label><strong id="left">—</strong></div><div class="metric"><label>Linha tracejada</label><strong id="dash">—</strong></div><div class="metric"><label>Borda direita</label><strong id="right">—</strong></div><div class="metric"><label>Centro</label><strong id="center">—</strong></div><div class="metric"><label>Curvatura</label><strong id="curve">—</strong></div><div class="metric"><label>Confiança</label><strong id="confidence">—</strong></div></div></div>
<div class="panel"><div class="ph"><span>TRAJETÓRIA</span><span>AMOSTRAS</span></div><div class="metrics" id="trajectory"><div class="metric"><label>Ponto 1</label><strong>—</strong></div><div class="metric"><label>Ponto 2</label><strong>—</strong></div><div class="metric"><label>Ponto 3</label><strong>—</strong></div><div class="metric"><label>Ponto 4</label><strong>—</strong></div></div></div></div></section>
<section class="view" id="sensors"><div class="panel"><div class="ph"><span>TECHLENS　|　TELEMETRIA</span><span>DIAGNÓSTICO UART</span></div><div class="metrics">
<div class="metric"><label>Quadros válidos</label><strong id="frames">0</strong></div><div class="metric"><label>Quadros inválidos</label><strong id="invalid">0</strong></div><div class="metric"><label>Bytes recebidos</label><strong id="bytes">0</strong></div><div class="metric"><label>Idade do quadro</label><strong id="age">—</strong></div></div><div class="info">A HUSKYLENS/K210 executa a visão computacional. O ESP32-S3 recebe coordenadas e amostras pela UART. <b>Esta tela não exibe vídeo</b>, pois o enlace transporta somente telemetria.</div></div></section>
<section class="view" id="settings"><div class="panel"><div class="ph"><span>TECHLENS　|　CONFIGURAÇÕES</span><span>INTERFACE</span></div><div class="settings">
<label class="setting"><span><b>Brilho</b><small>Ajuste visual deste navegador</small></span><input id="brightness" type="range" min="50" max="120" value="100"></label>
<label class="setting"><span><b>Orientação</b><small>Rotação do painel</small></span><select id="orientation"><option value="normal">NORMAL</option><option value="inverted">INVERTIDA</option></select></label>
<div class="info">Estas preferências alteram somente a apresentação web. Não modificam a câmera, o processamento de visão ou os parâmetros do robô.</div><button class="nav primary" id="save">SALVAR PREFERÊNCIAS</button></div></div></section>
<section class="view" id="system"><div class="panel"><div class="ph"><span>TECHLENS　|　SISTEMA</span><span>STATUS</span></div><div class="info">
<p><b>Wi-Fi:</b> TechLens · 192.168.4.1</p><p><b>Enlace:</b> UART2 · 115200 baud · 8N1 · RX GPIO18</p><p><b>Processamento:</b> HUSKYLENS SEN0305 / Kendryte K210</p><p><b>Protocolo:</b> HK v1 · opcode 0x82 · CRC-16/CCITT-FALSE</p><p><b>Sentido:</b> HUSKYLENS → ESP32-S3</p><p id="diag">Aguardando diagnóstico UART…</p></div></div></section>
<div class="nav"><button id="back">↶ VOLTAR</button><span class="hint">← → Navegar　 ·　 ENTER Selecionar　 ·　 ESC Voltar</span><button class="primary" id="next">SELECIONAR →</button></div>
<footer>TECHLENS · VISÃO EMBARCADA<br>Processamento de imagem na HUSKYLENS. ESP32-S3 dedicado à telemetria e interface web.</footer></div>
<script>
const $=id=>document.getElementById(id),ids=['home','race','sensors','system','settings'],menu=['race','sensors','system','settings'];let page='home',selected=0;
function show(id){page=id;ids.forEach(x=>$(x).classList.toggle('active',x===id));$('crumb').textContent=({home:'PAINEL PRINCIPAL / MODOS',race:'MODO CORRIDA / PISTA',sensors:'TELEMETRIA / SENSORES',system:'SISTEMA / DIAGNÓSTICO',settings:'SISTEMA / CONFIGURAÇÕES'})[id]}
document.querySelectorAll('[data-go]').forEach(b=>b.onclick=()=>show(b.dataset.go));
function move(n){selected=(selected+n+menu.length)%menu.length;document.querySelectorAll('.mode').forEach((b,i)=>b.classList.toggle('sel',i===selected))}
$('back').onclick=()=>show('home');$('next').onclick=()=>page==='home'?show(menu[selected]):show('home');
document.onkeydown=e=>{if(e.key==='ArrowLeft')move(-1);if(e.key==='ArrowRight')move(1);if(e.key==='Enter'&&page==='home')show(menu[selected]);if(e.key==='Escape')show('home')};
function apply(){document.documentElement.style.setProperty('--bright',Number($('brightness').value)/100);$('track').style.transform=$('orientation').value==='inverted'?'rotate(180deg)':'none'}
try{let p=JSON.parse(localStorage.getItem('techlens-ui')||'{}');$('brightness').value=p.brightness||100;$('orientation').value=p.orientation||'normal'}catch(e){}$('brightness').oninput=apply;$('orientation').onchange=apply;apply();
$('save').onclick=()=>{localStorage.setItem('techlens-ui',JSON.stringify({brightness:$('brightness').value,orientation:$('orientation').value}));$('save').textContent='PREFERÊNCIAS SALVAS'};
const cv=$('track'),ctx=cv.getContext('2d');function draw(d){let w=cv.width,h=cv.height;ctx.clearRect(0,0,w,h);ctx.fillStyle='#0b0911';ctx.fillRect(0,0,w,h);ctx.strokeStyle='#30213f';ctx.lineWidth=1;for(let x=0;x<w;x+=40){ctx.beginPath();ctx.moveTo(x,0);ctx.lineTo(x,h);ctx.stroke()}for(let y=0;y<h;y+=40){ctx.beginPath();ctx.moveTo(0,y);ctx.lineTo(w,y);ctx.stroke()}let ys=[65,145,225,305],pts=[];for(let i=0;i<4;i++)if(d.mask&(1<<i))pts.push([d.tx[i]*w/(d.width||320),ys[i]]);ctx.strokeStyle='#A855F7';ctx.lineWidth=7;ctx.shadowColor='#A855F7';ctx.shadowBlur=12;if(pts.length>1){ctx.beginPath();pts.forEach((p,i)=>i?ctx.lineTo(p[0],p[1]):ctx.moveTo(p[0],p[1]));ctx.stroke()}ctx.shadowBlur=0;if(d.fresh&&d.haveCenter){ctx.fillStyle='#C084FC';ctx.beginPath();ctx.arc(d.center*w/(d.width||320),h/2,9,0,7);ctx.fill()}ctx.strokeStyle='#F5F3FF';ctx.setLineDash([12,15]);ctx.beginPath();ctx.moveTo(w/2,0);ctx.lineTo(w/2,h);ctx.stroke();ctx.setLineDash([])}
const states={0:'SEM LINHA ESTÁVEL',1:'PISTA COMPLETA',2:'ESQUERDA + CENTRO',3:'CENTRO + DIREITA',4:'DUAS BORDAS',5:'SOMENTE BORDA ESQUERDA',6:'SOMENTE BORDA DIREITA'};
async function tick(){try{let r=await fetch('/race?'+Date.now(),{cache:'no-store'}),d=await r.json();$('conn').textContent=d.fresh?'UART CONECTADA':'AGUARDANDO CÂMERA';$('left').textContent=d.fresh&&d.haveLeft?d.left+' px':'—';$('dash').textContent=d.fresh&&d.haveDash?d.dash+' px':'—';$('right').textContent=d.fresh&&d.haveRight?d.right+' px':'—';$('center').textContent=d.fresh&&d.haveCenter?d.center+' px':'—';$('curve').textContent=d.fresh&&d.haveCenter?(d.curve>0?'+':'')+d.curve+' px':'—';$('confidence').textContent=d.fresh&&d.haveCenter?d.confidence+'%':'—';$('state').textContent=d.fresh?(states[d.state]||'DADOS RECEBIDOS'):'AGUARDANDO DADOS DA PISTA';$('frames').textContent=d.frames;$('invalid').textContent=d.invalid;$('bytes').textContent=d.rxBytes;$('age').textContent=d.age===4294967295?'—':d.age+' ms';$('diag').textContent='UART: '+d.frames+' válidos · '+d.invalid+' inválidos · '+d.rxBytes+' bytes';let t=$('trajectory').querySelectorAll('strong');for(let i=0;i<4;i++)t[i].textContent=d.fresh&&(d.mask&(1<<i))?d.tx[i]+' px':'—';if(d.fresh)draw(d)}catch(e){$('conn').textContent='ERRO DE CONEXÃO'}setTimeout(tick,200)}tick();
</script></body></html>
"""

latest = {
    "left": 0, "right": 0, "dash": 0, "center": 0,
    "width": 0, "height": 0, "tx": [0, 0, 0, 0], "mask": 0,
    "state": 0, "curve": 0, "confidence": 0, "frame": 0,
    "received_at": 0, "valid": False, "haveLeft": False,
    "haveDash": False, "haveRight": False, "haveCenter": False
}
uart_frames = 0
uart_invalid = 0
uart_rx_bytes = 0
rx_buffer = bytearray()
rx_partial_at = 0


def crc16(data):
    crc = 0xFFFF
    for value in data:
        crc ^= value << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def u16(data, offset):
    return data[offset] | (data[offset + 1] << 8)


def u32(data, offset):
    return (data[offset] | (data[offset + 1] << 8) |
            (data[offset + 2] << 16) | (data[offset + 3] << 24))


def decode_frame(frame):
    global latest
    size = len(frame)
    if size < 20 or frame[2] != 1 or frame[3] != 0x82:
        return False
    payload_size = u16(frame, 6)
    if payload_size < 10 or payload_size > 160 or size != 10 + payload_size:
        return False
    if u16(frame, 8 + payload_size) != crc16(frame[2:8 + payload_size]):
        return False

    payload = frame[8:8 + payload_size]
    count = payload[5]
    if payload[4] != 6 or count > 8 or payload_size != 10 + count * 16:
        return False

    data = {
        "left": 0, "right": 0, "dash": 0, "center": 0,
        "width": u16(payload, 6), "height": u16(payload, 8),
        "tx": [0, 0, 0, 0], "mask": 0, "state": 0,
        "curve": 0, "confidence": 0, "frame": u32(payload, 0),
        "received_at": time.ticks_ms(), "valid": False,
        "haveLeft": False, "haveDash": False,
        "haveRight": False, "haveCenter": False
    }

    for index in range(count):
        offset = 10 + index * 16
        item_id = u16(payload, offset + 2)
        value = u16(payload, offset + 4)
        if item_id == 1:
            data["left"] = value
            data["haveLeft"] = True
        elif item_id == 2:
            data["right"] = value
            data["haveRight"] = True
        elif item_id == 3:
            data["dash"] = value
            data["haveDash"] = True
        elif item_id == 4:
            data["center"] = value
            data["curve"] = u16(payload, offset + 14)
            if data["curve"] & 0x8000:
                data["curve"] -= 0x10000
            data["confidence"] = u16(payload, offset + 12)
            data["state"] = payload[offset + 1]
            data["haveCenter"] = 1 <= data["state"] <= 4
        elif 5 <= item_id <= 8:
            point = item_id - 5
            data["tx"][point] = value
            data["mask"] |= 1 << point

    data["valid"] = data["haveCenter"] and data["state"] != 0
    latest = data
    return True


def drop_rx(count):
    global rx_buffer
    rx_buffer = bytearray(rx_buffer[count:])


def clear_rx():
    global rx_buffer
    rx_buffer = bytearray()


def process_uart(uart):
    global uart_frames, uart_invalid, uart_rx_bytes, rx_partial_at
    available = uart.any()
    if available:
        chunk = uart.read(available)
        if chunk:
            rx_buffer.extend(chunk)
            uart_rx_bytes += len(chunk)
            rx_partial_at = time.ticks_ms()

    if rx_buffer and time.ticks_diff(time.ticks_ms(), rx_partial_at) > FRAME_TIMEOUT_MS:
        clear_rx()
        uart_invalid += 1
        return

    while len(rx_buffer) >= 2:
        start = rx_buffer.find(b"HK")
        if start < 0:
            keep_h = rx_buffer[-1] == 0x48
            clear_rx()
            if keep_h:
                rx_buffer.append(0x48)
            return
        if start:
            drop_rx(start)
        if len(rx_buffer) < 8:
            return

        payload_size = u16(rx_buffer, 6)
        if payload_size < 10 or payload_size > 160:
            drop_rx(1)
            uart_invalid += 1
            continue

        total_size = 10 + payload_size
        if len(rx_buffer) < total_size:
            return
        frame = bytes(rx_buffer[:total_size])
        drop_rx(total_size)
        if decode_frame(frame):
            uart_frames += 1
        else:
            uart_invalid += 1


def race_payload():
    age = 0xFFFFFFFF
    fresh = False
    if latest["received_at"]:
        age = time.ticks_diff(time.ticks_ms(), latest["received_at"])
        fresh = 0 <= age < DATA_FRESH_MS
    return {
        "fresh": fresh,
        "valid": latest["valid"] if fresh else False,
        "left": latest["left"], "dash": latest["dash"],
        "right": latest["right"], "center": latest["center"],
        "curve": latest["curve"], "confidence": latest["confidence"] // 10,
        "frame": latest["frame"], "width": latest["width"],
        "height": latest["height"], "tx": latest["tx"],
        "mask": latest["mask"] if fresh else 0,
        "state": latest["state"] if fresh else 0,
        "haveLeft": latest["haveLeft"] if fresh else False,
        "haveDash": latest["haveDash"] if fresh else False,
        "haveRight": latest["haveRight"] if fresh else False,
        "haveCenter": latest["valid"] if fresh else False,
        "frames": uart_frames, "invalid": uart_invalid,
        "rxBytes": uart_rx_bytes, "age": age
    }


def send_response(client, status, content_type, body):
    if isinstance(body, str):
        body = body.encode()
    header = ("HTTP/1.1 " + status + "\r\n"
              "Content-Type: " + content_type + "\r\n"
              "Content-Length: " + str(len(body)) + "\r\n"
              "Cache-Control: no-store\r\n"
              "Connection: close\r\n\r\n")
    client.sendall(header.encode())
    if body:
        client.sendall(body)


def handle_client(client):
    try:
        client.settimeout(0.5)
        request = client.recv(1024)
        if not request:
            return
        first_line = request.split(b"\r\n", 1)[0].split()
        if len(first_line) < 2:
            send_response(client, "400 Bad Request", "text/plain", "Bad Request")
            return
        path = first_line[1].split(b"?", 1)[0]
        if path == b"/":
            send_response(client, "200 OK", "text/html; charset=utf-8", PAGE)
        elif path == b"/race":
            send_response(client, "200 OK", "application/json; charset=utf-8",
                          json.dumps(race_payload()))
        elif path == b"/favicon.ico":
            send_response(client, "204 No Content", "image/x-icon", b"")
        else:
            send_response(client, "404 Not Found", "text/plain; charset=utf-8", "Not Found")
    except OSError:
        pass
    finally:
        try:
            client.close()
        except Exception:
            pass


def start_wifi():
    ap = network.WLAN(network.AP_IF)
    ap.active(True)
    ap.config(essid=AP_NAME, password=AP_PASSWORD)
    while not ap.active():
        time.sleep_ms(100)
    print("Wi-Fi:", AP_NAME)
    print("IP:", ap.ifconfig()[0])
    return ap


def main():
    uart = machine.UART(
        2, baudrate=CAM_BAUD, bits=8, parity=None, stop=1,
        rx=CAM_RX, tx=-1, rxbuf=2048, timeout=0
    )
    start_wifi()
    server = socket.socket()
    server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    server.bind(("0.0.0.0", HTTP_PORT))
    server.listen(2)
    server.settimeout(0)
    print("TechLens MicroPython: http://192.168.4.1/")

    while True:
        process_uart(uart)
        try:
            client, address = server.accept()
            handle_client(client)
        except OSError:
            pass
        time.sleep_ms(2)


main()
