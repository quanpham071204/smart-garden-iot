#include "garden.h"

// Auto mode: hysteresis thresholds from config.h. Manual mode: outputs are
// only changed by RPC / web commands, this task leaves them alone.
void control_task(void *pvParameters)
{
    while (1)
    {
        if (garden.autoMode && garden.sensorsReady)
        {
            float soil = garden.soil;
            float temp = glob_temperature;
            if (!garden.pump && soil < SOIL_PUMP_ON_BELOW)
                garden_set_pump(true);
            else if (garden.pump && soil > SOIL_PUMP_OFF_ABOVE)
                garden_set_pump(false);

            // temp < 0 means a failed DHT read (-1): ignore it
            if (temp >= 0)
            {
                if (!garden.fan && temp > TEMP_FAN_ON_ABOVE)
                    garden_set_fan(true);
                else if (garden.fan && temp < TEMP_FAN_OFF_BELOW)
                    garden_set_fan(false);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(CONTROL_PERIOD_MS));
    }
}
