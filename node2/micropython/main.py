# node2 (Yolo:Bit ESP32-S3, MicroPython): sends its light level to node1 over ESP-NOW.
# Packet layout must match node1/include/espnow_msg.h (packed: u8 id, u8 kind, u16 value, u32 counter).
import espnow
import network
import struct
import time

from yolobit import *

NODE_ID = 2
KIND_LIGHT = 0
WIFI_CHANNEL = 11  # the "WiFi channel: N" line printed by node1
NODE1_MAC = b"\xa4\xcb\x8f\xf1\x10\x9c"
SEND_PERIOD_S = 2

wlan = network.WLAN(network.STA_IF)
wlan.active(True)
wlan.disconnect()
wlan.config(channel=WIFI_CHANNEL)

esp = espnow.ESPNow()
esp.active(True)
try:
    esp.add_peer(NODE1_MAC)
except OSError:
    pass  # already added (soft reboot)

counter = 0
while True:
    counter += 1
    value = max(0, min(100, int(light_level())))
    msg = struct.pack("<BBHI", NODE_ID, KIND_LIGHT, value, counter)
    try:
        ok = esp.send(NODE1_MAC, msg)  # True when node1 acknowledged
    except OSError as err:
        ok = err
    print("sent #%d light=%d ack=%s" % (counter, value, ok))
    time.sleep(SEND_PERIOD_S)
