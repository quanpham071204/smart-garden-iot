#include "garden.h"
#include "espnow_msg.h"
#include <WiFi.h>
#include <esp_now.h>

// Runs in the WiFi task context: copy the packet into shared state
static void on_recv(const esp_now_recv_info_t *info, const uint8_t *data, int len)
{
    if (len != sizeof(espnow_msg_t))
        return;
    espnow_msg_t msg;
    memcpy(&msg, data, sizeof(msg));
    portENTER_CRITICAL(&garden_mux);
    garden.node2Id = msg.id;
    garden.node2Kind = msg.kind;
    garden.node2Value = msg.value;
    garden.node2Counter = msg.counter;
    garden.node2Valid = true;
    portEXIT_CRITICAL(&garden_mux);
}

void espnow_task(void *pvParameters)
{
    // ESP-NOW shares the radio with WiFi STA: wait until connected so both use the same channel
    while (WiFi.status() != WL_CONNECTED)
        vTaskDelay(pdMS_TO_TICKS(500));

    Serial.printf("WiFi channel: %d (set the same channel in node2 config)\n", WiFi.channel());

    if (esp_now_init() != ESP_OK)
    {
        Serial.println("ESP-NOW init failed");
        vTaskDelete(NULL);
    }
    esp_now_register_recv_cb(on_recv);
    Serial.println("ESP-NOW receiver ready, MAC: " + WiFi.macAddress());

    // Log the channel periodically; the router may change it after a reconnect
    int lastCh = WiFi.channel();
    while (1)
    {
        if (WiFi.status() == WL_CONNECTED && WiFi.channel() != lastCh)
        {
            lastCh = WiFi.channel();
            Serial.printf("WiFi channel changed: %d\n", lastCh);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}
