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
<html lang="pt-BR"><head>
<meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="theme-color" content="#090711"><title>TechLens · Corrida</title>
<style>
:root{color-scheme:dark;--bg:#090711;--panel:#11101A;--purple:#A855F7;--light:#C084FC;--deep:#6D28D9;--text:#F5F3FF;--muted:#AAA2BC;--line:#30213F}
*{box-sizing:border-box}body{margin:0;padding:24px;background:radial-gradient(ellipse at 50% -20%,#29133f 0,transparent 55%),var(--bg);color:var(--text);font:15px system-ui,-apple-system,Segoe UI,sans-serif}
header,main,.status,canvas,footer{max-width:900px;margin-left:auto;margin-right:auto}
header{display:flex;align-items:center;justify-content:space-between;gap:16px;margin-bottom:22px}
.brand{display:flex;align-items:center;gap:12px}.logo{width:42px;height:42px;border:1px solid var(--purple);border-radius:13px;display:grid;place-items:center;color:var(--light);font-weight:900;font-size:20px;box-shadow:0 0 24px #A855F733}
h1{font-size:1.25rem;letter-spacing:.08em;margin:0}.tag{color:var(--muted);font-size:.75rem;letter-spacing:.12em;text-transform:uppercase}
.mode{border:1px solid var(--deep);border-radius:999px;padding:7px 12px;color:var(--light);font-size:.75rem;letter-spacing:.08em}
h2{font-size:1rem;margin:0 0 14px;color:var(--muted);font-weight:600}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(145px,1fr));gap:12px}
.card{background:linear-gradient(145deg,#171321,var(--panel));border:1px solid var(--line);border-radius:15px;padding:16px;min-height:104px;box-shadow:0 8px 24px #0004}
.label{font-size:.78rem;color:var(--muted);min-height:34px}.value{font-size:1.8rem;font-weight:750;letter-spacing:-.04em;color:var(--light);margin-top:5px}
.status{margin-top:16px;padding:14px 16px;border:1px solid var(--line);border-radius:13px;background:#11101Acc;font-weight:650}
.status.ok{border-color:var(--deep);color:var(--light)}
canvas{display:block;width:100%;height:auto;margin-top:14px;border:1px solid var(--line);border-radius:15px;background:#0d0a15}
footer{margin-top:12px;color:var(--muted);font-size:.76rem;line-height:1.6}
@media(max-width:480px){body{padding:16px}.card{min-height:92px;padding:13px}.value{font-size:1.55rem}}
</style></head><body>
<header><div class="brand"><div class="logo">T</div><div><h1>TECHLENS</h1><div class="tag">Vision telemetry system</div></div></div><div class="mode">MODO CORRIDA</div></header>
<h2>Dados da pista</h2>
<main>
<section class="card"><div class="label">Borda esquerda</div><div id="l" class="value">—</div></section>
<section class="card"><div class="label">Linha tracejada</div><div id="d" class="value">—</div></section>
<section class="card"><div class="label">Borda direita</div><div id="r" class="value">—</div></section>
<section class="card"><div class="label">Trajetória central</div><div id="c" class="value">—</div></section>
<section class="card"><div class="label">Curvatura estimada</div><div id="k" class="value">—</div></section>
</main>
<div id="state" class="status">Aguardando dados da câmera…</div>
<canvas id="track" width="320" height="180"></canvas><footer id="s">Iniciando diagnóstico UART…</footer>
<script>
const el=id=>document.getElementById(id),cv=el('track'),cx=cv.getContext('2d');
const labels={0:'Quadro recebido; nenhuma linha estável',1:'PISTA COMPLETA — 3 linhas',2:'Borda esquerda + centro — corrigir para a direita',3:'Centro + borda direita — corrigir para a esquerda',4:'Duas bordas detectadas; tracejada ausente',5:'Só borda esquerda — corrigir para a direita',6:'Só borda direita — corrigir para a esquerda'};
function draw(d){cx.clearRect(0,0,320,180);cx.strokeStyle='#49305F';cx.setLineDash([5,5]);cx.lineWidth=1;cx.beginPath();cx.moveTo(d.width/2,0);cx.lineTo(d.width/2,180);cx.stroke();cx.setLineDash([]);cx.strokeStyle='#A855F7';cx.lineWidth=4;cx.lineCap='round';cx.lineJoin='round';cx.beginPath();let started=false;for(let i=0;i<4;i++)if(d.mask&(1<<i)){const x=d.tx[i]*320/d.width,y=(33+i*16)*180/100;if(!started){cx.moveTo(x,y);started=true}else cx.lineTo(x,y)}if(started)cx.stroke()}
async function tick(){try{const response=await fetch('/race?'+Date.now(),{cache:'no-store'}),d=await response.json();el('l').textContent=d.fresh&&d.haveLeft?d.left+' px':'—';el('d').textContent=d.fresh&&d.haveDash?d.dash+' px':'—';el('r').textContent=d.fresh&&d.haveRight?d.right+' px':'—';el('c').textContent=d.fresh&&d.haveCenter?d.center+' px':'—';el('k').textContent=d.fresh&&d.haveCenter?((d.curve>0?'+':'')+d.curve+' px'):'—';el('state').textContent=d.fresh?(labels[d.state]||'Dados recebidos'):(d.frames?'Sem quadro UART recente':'Sem quadros UART da câmera');el('state').className='status'+(d.fresh?' ok':'');el('s').textContent='UART: '+d.frames+' quadros · '+d.invalid+' inválidos · RX '+d.rxBytes+' bytes · idade '+d.age+' ms';if(d.fresh&&d.width&&d.height)draw(d)}catch(e){el('state').textContent='Site sem resposta';el('state').className='status'}setTimeout(tick,200)}
tick();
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
