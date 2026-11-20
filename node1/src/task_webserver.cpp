#include "task_webserver.h"
#include "garden.h"

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");

bool webserver_isrunning = false;

void Webserver_sendata(String data)
{
    if (ws.count() > 0)
    {
        ws.textAll(data); // Gửi đến tất cả client đang kết nối
        Serial.println("📤 Đã gửi dữ liệu qua WebSocket: " + data);
    }
    else
    {
        Serial.println("⚠️ Không có client WebSocket nào đang kết nối!");
    }
}

void onEvent(AsyncWebSocket *server, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len)
{
    if (type == WS_EVT_CONNECT)
    {
        Serial.printf("WebSocket client #%u connected from %s\n", client->id(), client->remoteIP().toString().c_str());
    }
    else if (type == WS_EVT_DISCONNECT)
    {
        Serial.printf("WebSocket client #%u disconnected\n", client->id());
    }
    else if (type == WS_EVT_DATA)
    {
        AwsFrameInfo *info = (AwsFrameInfo *)arg;

        if (info->opcode == WS_TEXT)
        {
            String message;
            message += String((char *)data).substring(0, len);
            // parseJson(message, true);
            handleWebSocketMessage(message);
        }
    }
}

void connnectWSV()
{
    ws.onEvent(onEvent);
    server.addHandler(&ws);
    // "/" shows the garden dashboard once on the LAN; in AP mode it shows the WiFi setup page
    server.on("/", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(LittleFS, WiFi.getMode() == WIFI_AP ? "/index.html" : "/garden.html", "text/html"); });
    server.on("/settings", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(LittleFS, "/index.html", "text/html"); });
    server.on("/garden", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(LittleFS, "/garden.html", "text/html"); });
    // T07: JSON state + control endpoints for the garden page
    server.on("/api/state", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(200, "application/json", garden_state_json()); });
    server.on("/api/cmd", HTTP_POST, [](AsyncWebServerRequest *request)
              {
        // Form fields: pump=0|1, fan=0|1, mode=auto|manual
        // Same login as /update when SECRET_OTA_PASS is set in secrets.h (empty = open, lab demo)
        if (strlen(SECRET_OTA_PASS) > 0 && !request->authenticate(SECRET_OTA_USER, SECRET_OTA_PASS))
            return request->requestAuthentication();
        if (request->hasParam("mode", true))
            garden_set_mode(request->getParam("mode", true)->value() == "auto");
        if (request->hasParam("pump", true))
        {
            garden_set_mode(false);
            garden_set_pump(request->getParam("pump", true)->value() == "1");
        }
        if (request->hasParam("fan", true))
        {
            garden_set_mode(false);
            garden_set_fan(request->getParam("fan", true)->value() == "1");
        }
        coreiot_publish_attributes();
        request->send(200, "application/json", garden_state_json()); });
    server.on("/script.js", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(LittleFS, "/script.js", "application/javascript"); });
    server.on("/styles.css", HTTP_GET, [](AsyncWebServerRequest *request)
              { request->send(LittleFS, "/styles.css", "text/css"); });
    server.begin();
    // /update (OTA) asks for a login when SECRET_OTA_PASS is set in secrets.h; empty = open (lab demo)
    if (strlen(SECRET_OTA_PASS) > 0)
        ElegantOTA.setAuth(SECRET_OTA_USER, SECRET_OTA_PASS);
    ElegantOTA.begin(&server);
    webserver_isrunning = true;
}

void Webserver_stop()
{
    ws.closeAll();
    server.end();
    webserver_isrunning = false;
}

void Webserver_reconnect()
{
    if (!webserver_isrunning)
    {
        connnectWSV();
    }
    ElegantOTA.loop();
}
