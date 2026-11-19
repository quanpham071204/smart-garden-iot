#ifndef __GARDEN_H__
#define __GARDEN_H__

#include <Arduino.h>
#include "config.h"
#include "global.h"

// Shared state of the garden (written by sensor/control/web/MQTT tasks).
// Single-word fields: plain volatile access is enough for this demo.
struct GardenState
{
    volatile float soil;    // %
    volatile float light;   // %
    volatile bool pump;
    volatile bool fan;
    volatile bool autoMode; // true = auto, false = manual
    volatile bool sensorsReady; // set after the first soil/light reading; control waits for it
    // last ESP-NOW packet from node2
    volatile bool node2Valid;
    volatile uint8_t node2Id;
    volatile uint8_t node2Kind;
    volatile uint16_t node2Value;
    volatile uint32_t node2Counter;
};

extern GardenState garden;
// Protects the multi-field ESP-NOW packet copy (writer: WiFi task, readers: JSON/LCD)
extern portMUX_TYPE garden_mux;

// Tasks
void sensors_task(void *pvParameters);
void control_task(void *pvParameters);
void lcd_task(void *pvParameters);
void espnow_task(void *pvParameters);

// Actuators / mode (manual commands call these)
void garden_init_pins();
void garden_set_pump(bool on);
void garden_set_fan(bool on);
void garden_set_mode(bool autoMode);

// JSON helpers: telemetry (flat) and full state for the web UI
String garden_telemetry_json();
String garden_state_json();

// MQTT side
// Ask the MQTT task to republish attributes (safe from any task)
void coreiot_publish_attributes();

#endif
