"""Simulated Smart Garden device for CoreIOT (extends Lab1 lab1_device.py).

Sends temperature, humidity, soil, light, pump, fan, fw_version every 5 s and
answers RPC setPump / setFan / setMode (plus getPump / getFan / getMode).
Token is read from the COREIOT_TOKEN environment variable (never hard-code it).

    COREIOT_TOKEN=<device token> python sim_device.py
    COREIOT_TOKEN=<device token> python sim_device.py --demo   # scripted events for RuleChain demo
"""
import json
import os
import random
import sys
import time

import paho.mqtt.client as mqtt

BROKER = os.environ.get("COREIOT_HOST", "app.coreiot.io")
PORT = int(os.environ.get("COREIOT_PORT", "1883"))
TOKEN = os.environ.get("COREIOT_TOKEN", "")
SEND_PERIOD = 5  # seconds
FW_VERSION = "1.0.0"

DEMO = "--demo" in sys.argv   # scripted dry-soil / high-temperature events (see step_sensors)
demo_tick = 0

MANUAL = "--manual" in sys.argv   # start in manual mode: the sim never switches outputs by itself,
                                   # so any pump/fan change in the log came from RPC (RuleChain/dashboard)

state = {"pump": False, "fan": False, "mode": "manual" if MANUAL else "auto"}
sensors = {"temperature": 29.0, "humidity": 65.0, "soil": 50.0, "light": 60.0}


def to_bool(value):
    if isinstance(value, str):
        return value.strip().lower() in ("true", "1", "on")
    return bool(value)


def on_connect(client, userdata, flags, reason_code, properties):
    if reason_code == 0:
        print("Connected to CoreIOT")
        client.subscribe("v1/devices/me/rpc/request/+")
        client.publish("v1/devices/me/attributes",
                       json.dumps({"fw_version": FW_VERSION, "mode": state["mode"]}))
    else:
        print("Connection failed:", reason_code)


def on_message(client, userdata, msg):
    request_id = msg.topic.split("/")[-1]
    try:
        req = json.loads(msg.payload)
    except json.JSONDecodeError:
        print("Invalid RPC payload:", msg.payload)
        return
    method, params = req.get("method", ""), req.get("params")
    print("RPC:", method, params)

    result = None
    if method in ("setPump", "setFan"):
        key = "pump" if method == "setPump" else "fan"
        state[key] = to_bool(params)
        state["mode"] = "manual"     # explicit command overrides auto (same as node1)
        result = state[key]
    elif method == "setMode":
        if str(params).lower() in ("auto", "manual"):
            state["mode"] = str(params).lower()
        result = state["mode"]
    elif method in ("getPump", "getFan", "getMode"):
        result = state[method[3:].lower()]
    else:
        print("Unknown method:", method)

    client.publish("v1/devices/me/rpc/response/" + request_id, json.dumps(result))
    client.publish("v1/devices/me/attributes", json.dumps(state))


def step_sensors():
    """Random walk; in auto mode apply the same thresholds as node1."""
    for k, (lo, hi, d) in {"temperature": (20, 45, 0.5), "humidity": (30, 95, 1.0),
                           "soil": (0, 100, 2.0), "light": (0, 100, 3.0)}.items():
        sensors[k] = min(hi, max(lo, sensors[k] + random.uniform(-d, d)))
    if DEMO:
        # Scripted events so RuleChain T12/T13 fire on cue (cycle = 48 ticks ~ 4 min):
        #   tick 0  : soil drops to 20 -> RuleChain setPump(true) -> soil rises 4/tick -> setPump(false) above 60
        #   tick 24 : temperature jumps to 37 for 10 ticks -> setFan(true) + High Temperature alarm, then 28
        global demo_tick
        t = demo_tick % 48
        demo_tick += 1
        if t == 0:
            sensors["soil"] = 20.0
        if t == 24:
            sensors["temperature"] = 37.0
        elif 24 < t < 34:
            sensors["temperature"] = 37.0
        elif t == 34:
            sensors["temperature"] = 28.0
    if state["pump"]:
        sensors["soil"] = min(100, sensors["soil"] + 4)   # watering raises soil moisture
    if state["mode"] == "auto":
        if sensors["soil"] < 30:
            state["pump"] = True
        elif sensors["soil"] > 60:
            state["pump"] = False
        if sensors["temperature"] > 33:
            state["fan"] = True
        elif sensors["temperature"] < 31:
            state["fan"] = False


def main():
    if not TOKEN:
        sys.exit("Set the COREIOT_TOKEN environment variable first.")
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id="garden-sim")
    client.username_pw_set(TOKEN)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()
    try:
        while True:
            step_sensors()
            data = {k: round(v, 1) for k, v in sensors.items()}
            data.update(pump=state["pump"], fan=state["fan"], fw_version=FW_VERSION)
            client.publish("v1/devices/me/telemetry", json.dumps(data), qos=1)
            print("Sent:", data)
            time.sleep(SEND_PERIOD)
    except KeyboardInterrupt:
        print("Stopping...")
    finally:
        client.loop_stop()
        client.disconnect()


if __name__ == "__main__":
    main()
