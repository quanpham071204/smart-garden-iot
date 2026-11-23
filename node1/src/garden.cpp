#include "garden.h"
#include <WiFi.h>
#include <ArduinoJson.h>

GardenState garden = {};
portMUX_TYPE garden_mux = portMUX_INITIALIZER_UNLOCKED;

// Consistent copy of the last ESP-NOW packet (all fields from the same packet)
struct Node2Snap
{
    bool valid;
    uint8_t id, kind;
    uint16_t value;
    uint32_t counter;
};

static Node2Snap node2_snapshot()
{
    Node2Snap s;
    portENTER_CRITICAL(&garden_mux);
    s.valid = garden.node2Valid;
    s.id = garden.node2Id;
    s.kind = garden.node2Kind;
    s.value = garden.node2Value;
    s.counter = garden.node2Counter;
    portEXIT_CRITICAL(&garden_mux);
    return s;
}

static void write_relay(uint8_t pin, bool on, bool activeHigh)
{
    digitalWrite(pin, (on == activeHigh) ? HIGH : LOW);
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
    write_relay(PUMP_PIN, on, PUMP_ACTIVE_HIGH != 0);
}

void garden_set_fan(bool on)
{
    garden.fan = on;
    write_relay(FAN_PIN, on, FAN_ACTIVE_HIGH != 0);
}

void garden_set_mode(bool autoMode)
{
    garden.autoMode = autoMode;
}

// Flat telemetry for CoreIOT
String garden_telemetry_json()
{
    StaticJsonDocument<384> doc;
    // A failed DHT read leaves -1: omit the key so RuleChain does not act on a bogus value
    if (glob_temperature >= 0)
        doc["temperature"] = glob_temperature;
    if (glob_humidity >= 0)
        doc["humidity"] = glob_humidity;
    doc["soil"] = garden.soil;
    doc["light"] = garden.light;
    doc["pump"] = (bool)garden.pump;
    doc["fan"] = (bool)garden.fan;
    doc["fw_version"] = FW_VERSION;
    Node2Snap n2 = node2_snapshot();
    if (n2.valid)
    {
        doc["node2_id"] = n2.id;
        if (n2.kind == 1)
            doc["node2_motion"] = n2.value;
        else
            doc["node2_light"] = n2.value;
        doc["node2_counter"] = n2.counter;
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
    Node2Snap n2 = node2_snapshot();
    doc["node2_valid"] = n2.valid;
    if (n2.valid)
    {
        doc["node2_id"] = n2.id;
        doc["node2_kind"] = n2.kind == 1 ? "motion" : "light";
        doc["node2_value"] = n2.value;
        doc["node2_counter"] = n2.counter;
    }
    String out;
    serializeJson(doc, out);
    return out;
}
