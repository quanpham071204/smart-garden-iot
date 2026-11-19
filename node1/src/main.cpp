#include "global.h"

#include "led_blinky.h"
#include "neo_blinky.h"
#include "temp_humi_monitor.h"
// #include "mainserver.h"
// #include "tinyml.h"
#include "coreiot.h"

// include task
#include "task_check_info.h"
#include "task_toogle_boot.h"
#include "task_wifi.h"
#include "task_webserver.h"
#include "task_core_iot.h"
#include "config.h"
#include "garden.h"
#include <Wire.h>

void setup()
{
  Serial.begin(115200);
  Serial.println("Smart Garden firmware v" FW_VERSION);
  Wire.begin(I2C_SDA, I2C_SCL);
  garden_init_pins();
  check_info_File(0);

  xTaskCreate(led_blinky, "Task LED Blink", 2048, NULL, 2, NULL);
  xTaskCreate(neo_blinky, "Task NEO Blink", 2048, NULL, 2, NULL);
  xTaskCreate(temp_humi_monitor, "Task TEMP HUMI Monitor", 2048, NULL, 2, NULL);
  // xTaskCreate(main_server_task, "Task Main Server" ,8192  ,NULL  ,2 , NULL);
#if ENABLE_TINYML
  // tinyml.cpp is excluded in platformio.ini; enable both together
  // xTaskCreate(tiny_ml_task, "Tiny ML Task", 2048, NULL, 2, NULL);
#endif
#if ENABLE_RS485
  // RS485 task unused in this project
#endif
  xTaskCreate(sensors_task, "Task Sensors", 2048, NULL, 2, NULL);
  xTaskCreate(control_task, "Task Control", 2048, NULL, 2, NULL);
  xTaskCreate(lcd_task, "Task LCD", 3072, NULL, 1, NULL);
  xTaskCreate(coreiot_task, "CoreIOT Task" ,8192  ,NULL  ,2 , NULL);
#if ENABLE_ESPNOW
  xTaskCreate(espnow_task, "Task ESP-NOW", 3072, NULL, 2, NULL);
#endif
  // xTaskCreate(Task_Toogle_BOOT, "Task_Toogle_BOOT", 4096, NULL, 2, NULL);
}

void loop()
{
  if (check_info_File(1))
  {
    if (!Wifi_reconnect())
    {
      Webserver_stop();
    }
    else
    {
      //CORE_IOT_reconnect();
    }
  }
  Webserver_reconnect();
}