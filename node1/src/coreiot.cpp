#include "coreiot.h"
#include "garden.h"

// CoreIOT / ThingsBoard MQTT client (PubSubClient). Server, port and token
// come from global.cpp (saved config or secrets.h defaults): nothing is hard-coded here.

static WiFiClient espClient;
static PubSubClient client(espClient);

static const char *TOPIC_TELEMETRY = "v1/devices/me/telemetry";
static const char *TOPIC_ATTRIBUTES = "v1/devices/me/attributes";
static const char *TOPIC_RPC_REQ = "v1/devices/me/rpc/request/+";
static const char *TOPIC_RPC_RESP = "v1/devices/me/rpc/response/";

static volatile bool attributesDirty = true;

// Thread-safe request: the MQTT task publishes on its next loop
void coreiot_publish_attributes()
{
    attributesDirty = true;
}

static void publish_attributes_now()
{
    if (!client.connected())
        return;
    StaticJsonDocument<256> doc;
    doc["fw_version"] = FW_VERSION;
    doc["mode"] = garden.autoMode ? "auto" : "manual";
    doc["pump"] = (bool)garden.pump;
    doc["fan"] = (bool)garden.fan;
    doc["localIp"] = WiFi.localIP().toString();
    doc["macAddress"] = WiFi.macAddress();
    doc["wifi_channel"] = WiFi.channel();
    String out;
    serializeJson(doc, out);
    client.publish(TOPIC_ATTRIBUTES, out.c_str());
    attributesDirty = false;
}

static bool to_bool(JsonVariant v)
{
    if (v.is<bool>())
        return v.as<bool>();
    if (v.is<const char *>())
    {
        String s = v.as<String>();
        s.toLowerCase();
        return s == "true" || s == "1" || s == "on";
    }
    return v.as<int>() != 0;
}

static String mode_json()
{
    return String("\"") + (garden.autoMode ? "auto" : "manual") + "\"";
}

static void callback(char *topic, byte *payload, unsigned int length)
{
    String t(topic);
    String requestId = t.substring(t.lastIndexOf('/') + 1);

    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, payload, length);
    if (error)
    {
        Serial.print("RPC parse failed: ");
        Serial.println(error.c_str());
        return;
    }

    const char *method = doc["method"] | "";
    JsonVariant params = doc["params"];
    String reply = "null";
    Serial.printf("RPC %s\n", method);

    if (strcmp(method, "setPump") == 0)
    {
        // An explicit command overrides auto mode: switch to manual
        garden_set_mode(false);
        garden_set_pump(to_bool(params));
        reply = garden.pump ? "true" : "false";
        attributesDirty = true;
    }
    else if (strcmp(method, "setFan") == 0)
    {
        garden_set_mode(false);
        garden_set_fan(to_bool(params));
        reply = garden.fan ? "true" : "false";
        attributesDirty = true;
    }
    else if (strcmp(method, "setMode") == 0)
    {
        String m = params.as<String>();
        m.toLowerCase();
        if (m == "auto" || m == "manual")
            garden_set_mode(m == "auto");
        reply = mode_json();
        attributesDirty = true;
    }
    else if (strcmp(method, "getPump") == 0)
        reply = garden.pump ? "true" : "false";
    else if (strcmp(method, "getFan") == 0)
        reply = garden.fan ? "true" : "false";
    else if (strcmp(method, "getMode") == 0)
        reply = mode_json();
    else
        Serial.println("Unknown RPC method");

    if (t.indexOf("/request/") >= 0 && requestId.length() > 0)
        client.publish((String(TOPIC_RPC_RESP) + requestId).c_str(), reply.c_str());
}

static bool mqtt_connect()
{
    String clientId = "garden-" + WiFi.macAddress();
    // CoreIOT: username = device access token, empty password
    if (client.connect(clientId.c_str(), CORE_IOT_TOKEN.c_str(), NULL))
    {
        Serial.println("Connected to CoreIOT");
        client.subscribe(TOPIC_RPC_REQ);
        attributesDirty = true;
        return true;
    }
    Serial.printf("MQTT connect failed, rc=%d\n", client.state());
    return false;
}

void coreiot_task(void *pvParameters)
{
    // Wait for the WiFi task to signal an Internet connection
    xSemaphoreTake(xBinarySemaphoreInternet, portMAX_DELAY);

    client.setServer(CORE_IOT_SERVER.c_str(), CORE_IOT_PORT.toInt());
    client.setCallback(callback);
    client.setBufferSize(768);

    uint32_t lastTelemetry = 0;
    while (1)
    {
        if (CORE_IOT_TOKEN.isEmpty())
        {
            Serial.println("No CoreIOT token configured (secrets.h or web settings)");
            vTaskDelay(pdMS_TO_TICKS(10000));
            continue;
        }
        if (!client.connected())
        {
            if (!mqtt_connect())
            {
                vTaskDelay(pdMS_TO_TICKS(5000));
                continue;
            }
        }
        client.loop();

        if (attributesDirty)
            publish_attributes_now();

        if (millis() - lastTelemetry >= TELEMETRY_PERIOD_MS)
        {
            lastTelemetry = millis();
            String payload = garden_telemetry_json();
            client.publish(TOPIC_TELEMETRY, payload.c_str());
            Serial.println("Published: " + payload);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
