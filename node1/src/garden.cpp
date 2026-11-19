#include "garden.h"
#include <WiFi.h>
#include <ArduinoJson.h>

GardenState garden = {};

static void write_relay(uint8_t pin, bool on)
{
    digitalWrite(pin, (on == (RELAY_ACTIVE_HIGH != 0)) ? HIGH : LOW);
}

void garden_init_pins()
{
    pinMode(PUMP_PIN, OUTPUT);
    pinMode(FAN_PIN, OUTPUT);
    garden.autoMode = true;
    garden_set_pump(false);
    garden_set_fan(false);
    analogReadResolution(12);
}

void garden_set_pump(bool on)
{
    garden.pump = on;
    write_relay(PUMP_PIN, on);
}

void garden_set_fan(bool on)
{
    garden.fan = on;
    write_relay(FAN_PIN, on);
}

void garden_set_mode(bool autoMode)
{
    garden.autoMode = autoMode;
}

// Flat telemetry for CoreIOT
String garden_telemetry_json()
{
    StaticJsonDocument<384> doc;
    doc["temperature"] = glob_temperature;
    doc["humidity"] = glob_humidity;
    doc["soil"] = garden.soil;
    doc["light"] = garden.light;
    doc["pump"] = (bool)garden.pump;
    doc["fan"] = (bool)garden.fan;
    doc["fw_version"] = FW_VERSION;
    if (garden.node2Valid)
    {
        doc["node2_id"] = garden.node2Id;
        if (garden.node2Kind == 1)
            doc["node2_motion"] = garden.node2Value;
        else
            doc["node2_light"] = garden.node2Value;
        doc["node2_counter"] = garden.node2Counter;
    }
    String out;
    serializeJson(doc, out);
    return out;
}

// State for the on-board web UI (adds mode and network info)
String garden_state_json()
{
    StaticJsonDocument<512> doc;
    doc["temperature"] = glob_temperature;
    doc["humidity"] = glob_humidity;
    doc["soil"] = garden.soil;
    doc["light"] = garden.light;
    doc["pump"] = (bool)garden.pump;
    doc["fan"] = (bool)garden.fan;
    doc["mode"] = garden.autoMode ? "auto" : "manual";
    doc["fw_version"] = FW_VERSION;
    doc["channel"] = WiFi.channel();
    doc["node2_valid"] = (bool)garden.node2Valid;
    if (garden.node2Valid)
    {
        doc["node2_id"] = garden.node2Id;
        doc["node2_kind"] = garden.node2Kind == 1 ? "motion" : "light";
        doc["node2_value"] = garden.node2Value;
        doc["node2_counter"] = garden.node2Counter;
    }
    String out;
    serializeJson(doc, out);
    return out;
}
