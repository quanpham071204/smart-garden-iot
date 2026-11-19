#include "garden.h"

// Map raw ADC to 0..100 % (works for inverted ranges too, e.g. dry > wet)
static float map_percent(int raw, int rawLow, int rawHigh)
{
    if (rawLow == rawHigh)
        return 0;
    float p = 100.0f * (float)(raw - rawLow) / (float)(rawHigh - rawLow);
    if (p < 0) p = 0;
    if (p > 100) p = 100;
    return p;
}

// Average a few samples to reduce ADC noise
static int read_avg(uint8_t pin)
{
    long sum = 0;
    for (int i = 0; i < 8; i++)
        sum += analogRead(pin);
    return (int)(sum / 8);
}

void sensors_task(void *pvParameters)
{
    while (1)
    {
        int soilRaw = read_avg(SOIL_PIN);
        int lightRaw = read_avg(LIGHT_PIN);
        // Log raw ADC (dùng để hiệu chỉnh SOIL_RAW_DRY/WET trong config.h)
        static uint8_t logDiv = 0;
        if (++logDiv >= 2) { logDiv = 0; Serial.printf("[sensors] soilRaw=%d lightRaw=%d\n", soilRaw, lightRaw); }
        // Soil: dry raw -> 0 %, wet raw -> 100 %
        garden.soil = map_percent(soilRaw, SOIL_RAW_DRY, SOIL_RAW_WET);
        garden.light = map_percent(lightRaw, LIGHT_RAW_DARK, LIGHT_RAW_BRIGHT);
        garden.sensorsReady = true;  // control_task must not act on the initial soil = 0
        vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
