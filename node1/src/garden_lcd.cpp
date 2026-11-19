#include "garden.h"
#include <Wire.h>
#include "LiquidCrystal_I2C.h"

static LiquidCrystal_I2C lcd(LCD_ADDR, 16, 2);

// Print a line padded to 16 chars so old text is overwritten
static void print_line(uint8_t row, const char *text)
{
    char buf[17];
    snprintf(buf, sizeof(buf), "%-16s", text);
    lcd.setCursor(0, row);
    lcd.print(buf);
}

void lcd_task(void *pvParameters)
{
    lcd.begin();
    lcd.backlight();
    lcd.clear();
    uint8_t page = 0;
    char l1[40], l2[40];
    while (1)
    {
        // Page 2 (node2 data from ESP-NOW) only exists once a packet has arrived
        bool hasNode2 = garden.node2Valid;
        if (page > (hasNode2 ? 2 : 1))
            page = 0;
        if (page == 0)
        {
            snprintf(l1, sizeof(l1), "Temp: %.1f C", glob_temperature);
            snprintf(l2, sizeof(l2), "Humi: %.1f %%", glob_humidity);
        }
        else if (page == 2)
        {
            portENTER_CRITICAL(&garden_mux);
            uint8_t id = garden.node2Id;
            uint8_t kind = garden.node2Kind;
            uint16_t value = garden.node2Value;
            uint32_t counter = garden.node2Counter;
            portEXIT_CRITICAL(&garden_mux);
            snprintf(l1, sizeof(l1), "N%u %s:%u", id, kind == 1 ? "Mot" : "Lt", value);
            snprintf(l2, sizeof(l2), "pkt #%lu", (unsigned long)counter);
        }
        else
        {
            snprintf(l1, sizeof(l1), "Soil:%2.0f%% Lt:%2.0f%%", garden.soil, garden.light);
            snprintf(l2, sizeof(l2), "P:%s F:%s %s", garden.pump ? "ON " : "OFF",
                     garden.fan ? "ON " : "OFF", garden.autoMode ? "AUTO" : "MAN");
        }
        print_line(0, l1);
        print_line(1, l2);
        page = (page + 1) % (hasNode2 ? 3 : 2);
        vTaskDelay(pdMS_TO_TICKS(LCD_PAGE_PERIOD_MS));
    }
}
