"""Smart Garden gateway.

T08: MQTT gateway to CoreIOT (ThingsBoard Gateway API) for local devices.
T09: z-score anomaly detection + CSV event log (also used for N06).
T10: small Flask web UI (latest values + control buttons).

Run without hardware:   python gateway.py --simulate
Local devices can POST  /ingest  {"device": "...", "data": {...}}  to feed real data.
"""
import argparse
import csv
import hmac
import json
import os
import random
import smtplib
import threading
from email.message import EmailMessage
import time
from pathlib import Path

import paho.mqtt.client as mqtt
from flask import Flask, Response, jsonify, request

from anomaly import ZScoreDetector

BASE = Path(__file__).resolve().parent
LOG_PATH = BASE / "logs" / "events.csv"
WATCHED_KEYS = ("temperature", "soil")  # keys checked for anomalies

app = Flask(__name__)
lock = threading.Lock()
devices = {}       # name -> {"values": {...}, "outputs": {...}, "ts": float}
detector = ZScoreDetector()
mqtt_client = None
log_lock = threading.Lock()


def load_env(path=BASE / ".env"):
    """Tiny .env loader (no extra dependency). Real env vars win."""
    if not path.exists():
        return
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, _, value = line.partition("=")
        os.environ.setdefault(key.strip(), value.strip())


def log_event(device, event, key="", value="", detail=""):
    """Append one row to logs/events.csv."""
    LOG_PATH.parent.mkdir(parents=True, exist_ok=True)
    with log_lock:
        new = not LOG_PATH.exists()
        with LOG_PATH.open("a", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            if new:
                w.writerow(["time", "device", "event", "key", "value", "detail"])
            w.writerow([time.strftime("%Y-%m-%d %H:%M:%S"), device, event, key, value, detail])


ALERT_COOLDOWN_S = 600      # at most one e-mail per device+key every 10 minutes
CRITICAL_TEMP = 35.0        # same threshold as the CoreIOT "High Temperature" alarm (T13)
_last_alert = {}


def send_alert(device, key, value, reason):
    """E-mail an alert (T13). Needs SMTP_HOST and ALERT_TO; silently skipped otherwise."""
    host, to = os.environ.get("SMTP_HOST", ""), os.environ.get("ALERT_TO", "")
    if not host or not to:
        return
    now = time.time()
    with log_lock:
        if now - _last_alert.get((device, key), 0) < ALERT_COOLDOWN_S:
            return
        _last_alert[(device, key)] = now

    def worker():
        try:
            msg = EmailMessage()
            msg["Subject"] = f"[Smart Garden] {reason}: {device} {key}={value}"
            msg["From"] = os.environ.get("SMTP_FROM", os.environ.get("SMTP_USER", "garden@localhost"))
            msg["To"] = to
            msg.set_content(f"{reason}\nDevice: {device}\n{key} = {value}\nTime: {time.strftime('%Y-%m-%d %H:%M:%S')}\n")
            port = int(os.environ.get("SMTP_PORT", "587"))
            with smtplib.SMTP(host, port, timeout=15, local_hostname="smart-garden") as s:
                if os.environ.get("SMTP_TLS", "1") == "1":
                    s.starttls()
                if os.environ.get("SMTP_USER"):
                    s.login(os.environ["SMTP_USER"], os.environ.get("SMTP_PASS", ""))
                s.send_message(msg)
            log_event(device, "email", key, value, f"sent to {to}")
        except Exception as e:  # network/auth errors must never stop the gateway
            log_event(device, "email", key, value, f"failed: {type(e).__name__}")

    threading.Thread(target=worker, daemon=True).start()


def ensure_device(name):
    if name not in devices:
        devices[name] = {"values": {}, "outputs": {"pump": False, "fan": False, "mode": "auto"},
                         "ts": 0.0}
        if mqtt_client is not None:
            mqtt_client.publish("v1/gateway/connect", json.dumps({"device": name}), qos=1)
    return devices[name]


def handle_data(name, values):
    """Store new values, run anomaly detection, forward telemetry upstream."""
    now_ms = int(time.time() * 1000)
    anomalies = []
    with lock:
        dev = ensure_device(name)
        dev["values"].update(values)
        dev["ts"] = time.time()
        for key in WATCHED_KEYS:
            if key in values and isinstance(values[key], (int, float)):
                is_anom, z, mean, std = detector.check(name, key, float(values[key]))
                if is_anom:
                    anomalies.append(key)
                    log_event(name, "anomaly", key, values[key], f"z={z:.2f} mean={mean:.2f} std={std:.2f}")
                    send_alert(name, key, values[key], "Anomaly detected")
        t = values.get("temperature")
        if isinstance(t, (int, float)) and t > CRITICAL_TEMP:
            send_alert(name, "temperature", t, "Critical temperature")
        dev["anomaly"] = bool(anomalies)
        out_values = dict(values)
        out_values["pump"] = dev["outputs"]["pump"]
        out_values["fan"] = dev["outputs"]["fan"]
        out_values["anomaly"] = 1 if anomalies else 0
    if mqtt_client is not None:
        payload = {name: [{"ts": now_ms, "values": out_values}]}
        mqtt_client.publish("v1/gateway/telemetry", json.dumps(payload), qos=1)


def apply_command(name, method, params):
    """Apply an RPC/web command to a local device. Returns the new value."""
    with lock:
        dev = ensure_device(name)
        out = dev["outputs"]
        if method in ("setPump", "setFan"):
            key = "pump" if method == "setPump" else "fan"
            out[key] = params if isinstance(params, bool) else str(params).lower() in ("true", "1", "on")
            out["mode"] = "manual"
            result = out[key]
        elif method == "setMode":
            if str(params).lower() in ("auto", "manual"):
                out["mode"] = str(params).lower()
            result = out["mode"]
        else:
            return None
    log_event(name, "command", method, json.dumps(result), "applied")
    return result


# ---------------- MQTT (Gateway API) ----------------

def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code == 0:
        print("Connected to CoreIOT as gateway")
        client.subscribe("v1/gateway/rpc", qos=1)
        with lock:
            for name in devices:
                client.publish("v1/gateway/connect", json.dumps({"device": name}), qos=1)
    else:
        print("MQTT connect failed:", reason_code)


def on_message(client, userdata, msg):
    # {"device": "X", "data": {"id": 1, "method": "setPump", "params": true}}
    try:
        req = json.loads(msg.payload)
        name = req["device"]
        data = req["data"]
    except (ValueError, KeyError, TypeError):
        print("Bad RPC payload:", msg.payload)
        return
    if not isinstance(data, dict):
        print("Bad RPC payload (data is not an object):", msg.payload)
        return
    result = apply_command(name, data.get("method", ""), data.get("params"))
    reply = {"device": name, "id": data.get("id"),
             "data": {"success": result is not None, "result": result}}
    client.publish("v1/gateway/rpc", json.dumps(reply), qos=1)


def start_mqtt():
    global mqtt_client
    token = os.environ.get("GATEWAY_TOKEN", "")
    if not token:
        print("GATEWAY_TOKEN not set: running local only (no CoreIOT connection)")
        return
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="smart-garden-gateway")
    client.username_pw_set(token)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect_async(os.environ.get("COREIOT_HOST", "app.coreiot.io"),
                         int(os.environ.get("COREIOT_PORT", "1883")), keepalive=60)
    client.loop_start()
    mqtt_client = client


# ---------------- Simulated local devices ----------------

def simulate_loop(period):
    names = ["garden-sim-1", "garden-sim-2"]
    state = {n: {"temperature": 28.0 + i, "soil": 50.0, "humidity": 65.0, "light": 60.0}
             for i, n in enumerate(names)}
    tick = 0
    while True:
        tick += 1
        for n in names:
            s = state[n]
            s["temperature"] += random.uniform(-0.3, 0.3)
            s["soil"] += random.uniform(-1.0, 1.0)
            s["humidity"] += random.uniform(-0.5, 0.5)
            s["light"] += random.uniform(-2, 2)
            values = {k: round(v, 1) for k, v in s.items()}
            if tick % 40 == 0 and n == names[0]:   # inject a spike now and then
                values["temperature"] = round(s["temperature"] + 12, 1)
            handle_data(n, values)
        time.sleep(period)


# ---------------- Web UI + API (T10) ----------------

PAGE = """<!DOCTYPE html><html lang="vi"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1"><title>Garden Gateway</title>
<style>body{font-family:Arial;margin:16px;background:#f1f6f1}table{border-collapse:collapse;background:#fff}
td,th{border:1px solid #ccc;padding:6px 10px}button{margin:2px;padding:6px 10px}.bad{color:#c00;font-weight:bold}</style>
</head><body><h2>Smart Garden Gateway</h2><table id="t"></table>
<script>
async function cmd(d,m,p){await fetch('/api/cmd',{method:'POST',headers:{'Content-Type':'application/json'},
 body:JSON.stringify({device:d,method:m,params:p})});load();}
async function load(){
 const s=await (await fetch('/api/state')).json();
 let h='<tr><th>Device</th><th>Temp</th><th>Humi</th><th>Soil</th><th>Light</th><th>Pump</th><th>Fan</th><th>Mode</th><th>Anomaly</th><th>Control</th></tr>';
 const esc=x=>String(x).replace(/[&<>"']/g,c=>({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;',"'":'&#39;'}[c]));
 for(const [n,d] of Object.entries(s)){const v=d.values,o=d.outputs;const e=esc(n);
  h+=`<tr><td>${e}</td><td>${esc(v.temperature??'-')}</td><td>${esc(v.humidity??'-')}</td><td>${esc(v.soil??'-')}</td><td>${esc(v.light??'-')}</td>
  <td>${o.pump?'ON':'OFF'}</td><td>${o.fan?'ON':'OFF'}</td><td>${esc(o.mode)}</td>
  <td class="${d.anomaly?'bad':''}">${d.anomaly?'YES':'no'}</td><td>
  <button data-d="${e}" onclick="cmd(this.dataset.d,'setPump',true)">Pump on</button><button data-d="${e}" onclick="cmd(this.dataset.d,'setPump',false)">Pump off</button>
  <button data-d="${e}" onclick="cmd(this.dataset.d,'setFan',true)">Fan on</button><button data-d="${e}" onclick="cmd(this.dataset.d,'setFan',false)">Fan off</button>
  <button data-d="${e}" onclick="cmd(this.dataset.d,'setMode','auto')">Auto</button></td></tr>`;}
 document.getElementById('t').innerHTML=h;}
load();setInterval(load,2000);
</script></body></html>"""


@app.before_request
def require_login():
    """HTTP Basic login for the UI, /api/cmd and /ingest when WEB_PASS is set (empty = open)."""
    pw = os.environ.get("WEB_PASS", "")
    if not pw:
        return None
    a = request.authorization
    user_ok = a is not None and hmac.compare_digest(a.username or "", os.environ.get("WEB_USER", "admin"))
    pass_ok = a is not None and hmac.compare_digest(a.password or "", pw)
    if user_ok and pass_ok:
        return None
    return Response("Login required", 401, {"WWW-Authenticate": 'Basic realm="Smart Garden"'})


@app.get("/")
def index():
    return PAGE


@app.get("/api/state")
def api_state():
    with lock:
        return jsonify(devices)


@app.post("/api/cmd")
def api_cmd():
    body = request.get_json(silent=True) or {}
    result = apply_command(body.get("device", ""), body.get("method", ""), body.get("params"))
    return jsonify({"ok": result is not None, "result": result})


@app.post("/ingest")
def ingest():
    """Local device pushes data: {"device": "...", "data": {...}}"""
    body = request.get_json(silent=True) or {}
    if not body.get("device") or not isinstance(body.get("data"), dict):
        return jsonify({"ok": False}), 400
    handle_data(body["device"], body["data"])
    return jsonify({"ok": True})


def main():
    load_env()
    ap = argparse.ArgumentParser(description="Smart Garden CoreIOT gateway")
    ap.add_argument("--simulate", action="store_true", help="generate fake data for 2 devices")
    ap.add_argument("--period", type=float, default=2.0, help="simulation period in seconds")
    ap.add_argument("--port", type=int, default=int(os.environ.get("WEB_PORT", "5000")))
    # The UI and /api/cmd have no login, so listen on this PC only unless told otherwise.
    # Use --host 0.0.0.0 only when other devices on a trusted LAN must POST to /ingest.
    ap.add_argument("--host", default=os.environ.get("WEB_HOST", "127.0.0.1"))
    args = ap.parse_args()

    start_mqtt()
    if args.simulate:
        threading.Thread(target=simulate_loop, args=(args.period,), daemon=True).start()
    app.run(host=args.host, port=args.port, threaded=True)


if __name__ == "__main__":
    main()
