#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "config.h"
#include "espnow_msg.h"

static const uint8_t peerMac[6] = NODE1_MAC;
static uint32_t counter = 0;

void setup()
{
    Serial.begin(115200);
    analogReadResolution(12);

    // STA mode without connecting; fix the radio channel to match node1's router
    WiFi.mode(WIFI_STA);
    WiFi.disconnect();
    esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW init failed");
        return;
    }

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, peerMac, 6);
    peer.channel = WIFI_CHANNEL;
    peer.encrypt = false;
    if (esp_now_add_peer(&peer) != ESP_OK)
        Serial.println("Failed to add peer");

    Serial.printf("node2 ready, own MAC %s, channel %d\n", WiFi.macAddress().c_str(), WIFI_CHANNEL);
}

void loop()
{
    int raw = analogRead(SENSOR_PIN);
    long pct = map(raw, SENSOR_RAW_MIN, SENSOR_RAW_MAX, 0, 100);
    pct = constrain(pct, 0, 100);

    espnow_msg_t msg;
    msg.id = NODE_ID;
    msg.kind = SENSOR_KIND;
    msg.value = (uint16_t)pct;
    msg.counter = ++counter;

    esp_err_t r = esp_now_send(peerMac, (const uint8_t *)&msg, sizeof(msg));
    Serial.printf("sent #%u value=%u result=%d\n", (unsigned)msg.counter, msg.value, (int)r);
    delay(SEND_PERIOD_MS);
}
