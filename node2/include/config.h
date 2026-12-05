#ifndef __NODE2_CONFIG_H__
#define __NODE2_CONFIG_H__

#define NODE_ID 2

// Analog sensor pin (ESP32 ADC1 input-only pin).
// TODO: confirm on board (Yolo:Bit pin for the light sensor)
#define SENSOR_PIN 34
#define SENSOR_KIND ESPNOW_KIND_LIGHT  // or ESPNOW_KIND_MOTION
#define SENSOR_RAW_MIN 0
#define SENSOR_RAW_MAX 4095

// Destination MAC of node1. Default = broadcast (works without knowing the MAC).
// Replace with node1's MAC (printed by node1 at boot) for reliable unicast.
#define NODE1_MAC {0xA4, 0xCB, 0x8F, 0xF1, 0x10, 0x9C}  // node1 log 2026-12-05

// WiFi channel of the router node1 is connected to (node1 prints it on Serial).
// ESP-NOW only works if both nodes use the same channel.
#define WIFI_CHANNEL 11  // node1 log 2026-12-05 (changes if the hotspot picks another channel)

#define SEND_PERIOD_MS 2000

#endif
