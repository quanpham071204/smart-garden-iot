#include "coreiot.h"
#include "garden.h"
#include <Update.h>
#include <Preferences.h>
#include <mbedtls/md.h>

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


// ---------------------------------------------------------------------------
// OTA from CoreIOT (ThingsBoard firmware protocol, T14).
// The firmware package is assigned to the device on CoreIOT (Advanced features ->
// OTA updates). The shared attributes fw_title / fw_version / fw_size /
// fw_checksum(_algorithm) tell the board what to download; the board then asks
// for the binary chunk by chunk over MQTT (v2/fw/request/<id>/chunk/<n>), writes
// it with the Arduino Update library, verifies the checksum and restarts.
// State is reported in telemetry (current_fw_*, fw_state).
// ---------------------------------------------------------------------------
static const size_t OTA_CHUNK = 4096;
static const uint32_t OTA_TIMEOUT_MS = 30000;
static const char *OTA_SHARED_KEYS = "{\"sharedKeys\":\"fw_title,fw_version,fw_size,fw_checksum,fw_checksum_algorithm\"}";

struct OtaState
{
    bool active = false;
    bool hashing = false;
    String version, algo, checksum;
    size_t size = 0, received = 0;
    uint32_t chunk = 0;
    uint32_t reqId = 0;
    uint32_t lastMs = 0;
    mbedtls_md_context_t md;
};
static OtaState ota;

// Loop guard: the version flashed by the last successful OTA is stored in NVS.
// If CoreIOT still offers that version after the restart but the running
// FW_VERSION differs (package built without bumping FW_VERSION), do not
// download it again and again.
static String ota_tried_get()
{
    Preferences p;
    p.begin("ota", true);
    String v = p.getString("tried", "");
    p.end();
    return v;
}

static void ota_tried_set(const String &v)
{
    Preferences p;
    p.begin("ota", false);
    if (v.isEmpty())
        p.remove("tried");
    else
        p.putString("tried", v);
    p.end();
}

static void ota_report(const char *state, const char *err = nullptr)
{
    if (!client.connected())
        return;
    StaticJsonDocument<256> doc;
    doc["current_fw_title"] = FW_TITLE;
    doc["current_fw_version"] = FW_VERSION;
    doc["fw_state"] = state;
    if (err)
        doc["fw_error"] = err;
    String out;
    serializeJson(doc, out);
    client.publish(TOPIC_TELEMETRY, out.c_str());
    Serial.printf("OTA state: %s%s%s\n", state, err ? " - " : "", err ? err : "");
}

static void ota_free_hash()
{
    if (ota.hashing)
    {
        mbedtls_md_free(&ota.md);
        ota.hashing = false;
    }
}

static void ota_fail(const char *why)
{
    Update.abort();
    ota_free_hash();
    ota.active = false;
    ota_tried_set("");
    ota_report("FAILED", why);
}

static void ota_request_chunk(uint32_t n)
{
    char topic[64];
    snprintf(topic, sizeof(topic), "v2/fw/request/%lu/chunk/%lu", (unsigned long)ota.reqId, (unsigned long)n);
    client.publish(topic, String(OTA_CHUNK).c_str());
}

static void ota_start(size_t size)
{
    if (!Update.begin(size))
    {
        ota_report("FAILED", "not enough flash / no OTA partition");
        return;
    }
    ota.algo.toUpperCase();
    mbedtls_md_type_t type = MBEDTLS_MD_NONE;
    if (ota.algo == "SHA256")
        type = MBEDTLS_MD_SHA256;
    else if (ota.algo == "MD5")
        type = MBEDTLS_MD_MD5;
    ota.hashing = false;
    if (type != MBEDTLS_MD_NONE && ota.checksum.length() > 0)
    {
        mbedtls_md_init(&ota.md);
        mbedtls_md_setup(&ota.md, mbedtls_md_info_from_type(type), 0);
        mbedtls_md_starts(&ota.md);
        ota.hashing = true;
    }
    else
        Serial.println("OTA: checksum not verified (unsupported algorithm or empty)");
    ota.size = size;
    ota.received = 0;
    ota.chunk = 0;
    ota.reqId = (uint32_t)(millis() % 100000) + 1;
    ota.lastMs = millis();
    ota.active = true;
    Serial.printf("OTA: downloading %s (%u bytes) from CoreIOT\n", ota.version.c_str(), (unsigned)size);
    ota_report("DOWNLOADING");
    ota_request_chunk(0);
}

static void ota_on_chunk(byte *payload, unsigned int length)
{
    if (!ota.active)
        return;
    if (length == 0)
        return ota_fail("empty chunk");
    if (Update.write(payload, length) != length)
        return ota_fail("flash write failed");
    if (ota.hashing)
        mbedtls_md_update(&ota.md, payload, length);
    ota.received += length;
    ota.chunk++;
    ota.lastMs = millis();
    if (ota.received < ota.size)
    {
        ota_request_chunk(ota.chunk);
        return;
    }
    ota_report("DOWNLOADED");
    if (ota.hashing)
    {
        uint8_t digest[32];
        mbedtls_md_finish(&ota.md, digest);
        size_t n = (ota.algo == "MD5") ? 16 : 32;
        String hex;
        char b[3];
        for (size_t i = 0; i < n; i++)
        {
            snprintf(b, sizeof(b), "%02x", digest[i]);
            hex += b;
        }
        String want = ota.checksum;
        want.toLowerCase();
        if (hex != want)
            return ota_fail("checksum mismatch");
    }
    ota_report("VERIFIED");
    if (!Update.end(true))
        return ota_fail("Update.end failed");
    ota_free_hash();
    ota.active = false;
    ota_tried_set(ota.version);
    ota_report("UPDATING");
    client.loop();
    vTaskDelay(pdMS_TO_TICKS(500));
    ESP.restart();
}

static void ota_on_attributes(byte *payload, unsigned int length)
{
    DynamicJsonDocument doc(768);
    if (deserializeJson(doc, payload, length))
        return;
    JsonObject src = doc["shared"].is<JsonObject>() ? doc["shared"].as<JsonObject>() : doc.as<JsonObject>();
    if (!src.containsKey("fw_version"))
        return;
    String version = src["fw_version"].as<String>();
    if (version == FW_VERSION)
    {
        ota_tried_set("");
        ota_report("UPDATED");
        return;
    }
    if (ota.active)
        return;
    if (ota_tried_get() == version)
    {
        ota_report("FAILED", "already flashed this version but FW_VERSION differs: bump FW_VERSION in config.h and rebuild the package");
        return;
    }
    size_t size = src["fw_size"] | 0;
    if (size == 0)
        return;
    ota.version = version;
    ota.algo = src["fw_checksum_algorithm"] | "";
    ota.checksum = src["fw_checksum"] | "";
    ota_start(size);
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
    if (t.startsWith("v2/fw/response/"))
    {
        ota_on_chunk(payload, length);
        return;
    }
    if (t == TOPIC_ATTRIBUTES || t.startsWith("v1/devices/me/attributes/response/"))
    {
        ota_on_attributes(payload, length);
        return;
    }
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
        client.subscribe(TOPIC_ATTRIBUTES);
        client.subscribe("v1/devices/me/attributes/response/+");
        client.subscribe("v2/fw/response/+/chunk/+");
        client.publish("v1/devices/me/attributes/request/1", OTA_SHARED_KEYS);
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
    client.setBufferSize(OTA_CHUNK + 512);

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

        if (ota.active && millis() - ota.lastMs > OTA_TIMEOUT_MS)
            ota_fail("download timeout");

        if (!ota.active && millis() - lastTelemetry >= TELEMETRY_PERIOD_MS)
        {
            lastTelemetry = millis();
            String payload = garden_telemetry_json();
            client.publish(TOPIC_TELEMETRY, payload.c_str());
            Serial.println("Published: " + payload);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
