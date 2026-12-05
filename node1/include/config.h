#ifndef __CONFIG_H__
#define __CONFIG_H__

// Central configuration for the Smart Garden firmware (node1).

#define FW_TITLE "smart-garden"
#define FW_VERSION "1.0.0"

// ---- Feature flags (1 = task enabled) ----
#define ENABLE_RS485 0   // teacher RS485 task, unused in this project
#define ENABLE_TINYML 0  // teacher TinyML task, excluded in platformio.ini
#define ENABLE_ESPNOW 1  // receive data from node2

// ---- I2C / on-board peripherals ----
#define I2C_SDA 11
#define I2C_SCL 12
#define LCD_ADDR 33  // 0x21 decimal 33

// ---- Grove ports: GPIOs are placeholders ----
// TODO: confirm on board (Grove D = white, Grove A = yellow)
#define SOIL_PIN 1    // confirmed with pinscan 2026-11-23: GPIO1 jumps 0 -> ~2450 when the probe is dipped in water
#define LIGHT_PIN 2   // confirmed with pinscan_stats 2026-11-23: GPIO2 = 3806 in light, 199 covered (second yellow port)
#define PUMP_PIN 10   // confirmed with pinscan 2026-12-05: USB switch module (pump) on white port D8-D7, runs on HIGH
#define FAN_PIN 8     // confirmed with pinscan 2026-12-05: mini fan module on white port D6-D5, runs on HIGH
#define RELAY_ACTIVE_HIGH 1  // set 0 if the relay module is active-low
// Per-output polarity (kit: pump via USB switch module, fan via fan module, not both relays).
// Default to RELAY_ACTIVE_HIGH; set 0 for an output that switches on a LOW level.
#ifndef PUMP_ACTIVE_HIGH
#define PUMP_ACTIVE_HIGH RELAY_ACTIVE_HIGH
#endif
#ifndef FAN_ACTIVE_HIGH
#define FAN_ACTIVE_HIGH RELAY_ACTIVE_HIGH
#endif

// ---- Soil moisture calibration (raw 12-bit ADC) ----
#define SOIL_RAW_DRY 0     // raw value in dry air (pinscan 2026-11-23: 0; the probe output rises with moisture)
#define SOIL_RAW_WET 2450  // raw value in water (pinscan: 2250-2775, median ~2450); re-check with [sensors] soilRaw
// ---- Light calibration (raw 12-bit ADC) ----
#define LIGHT_RAW_DARK 199   // raw value when covered (pinscan_stats 2026-11-23)
#define LIGHT_RAW_BRIGHT 3806  // raw value in room light; the sensor output rises with light

// ---- Local auto-mode thresholds ----
#define SOIL_PUMP_ON_BELOW 30.0f   // % soil moisture
#define SOIL_PUMP_OFF_ABOVE 60.0f
#define TEMP_FAN_ON_ABOVE 33.0f    // deg C
#define TEMP_FAN_OFF_BELOW 31.0f

// ---- Timing (ms) ----
#define SENSOR_PERIOD_MS 1000
#define CONTROL_PERIOD_MS 500
#define TELEMETRY_PERIOD_MS 5000
#define LCD_PAGE_PERIOD_MS 3000

// ---- CoreIOT defaults (token/WiFi come from secrets.h) ----
#define COREIOT_DEFAULT_HOST "app.coreiot.io"
#define COREIOT_DEFAULT_PORT "1883"

// Secrets: real file is git-ignored, falls back to the example.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.example.h"
#endif

// Optional OTA login for /update: set both in secrets.h; leaving the password empty keeps /update open
#ifndef SECRET_OTA_USER
#define SECRET_OTA_USER "admin"
#endif
#ifndef SECRET_OTA_PASS
#define SECRET_OTA_PASS ""
#endif

#endif
