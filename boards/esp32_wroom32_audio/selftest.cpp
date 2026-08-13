#include <Arduino.h>
#include <string.h>
#include <BluetoothSerial.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include "bsp.h"
#include "bsp_pins.h"

#if __has_include("wifi_secret.h")
#include "wifi_secret.h"
#endif

void test_flash(void);
void test_wifi(void);

static const char* BACKEND_BASE_URL = "https://esp32-cyber-backend.tj15982183241.workers.dev";
static const char* RADIO_ID = "bbc_global_podcast";
static const uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000;

static bool connect_probe_wifi(void)
{
#if defined(BSP_WIFI_SSID) && defined(BSP_WIFI_PASS)
    Serial.printf("[backend] WiFi SSID configured: yes (%s)\n", BSP_WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(BSP_WIFI_SSID, BSP_WIFI_PASS);

    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_CONNECT_TIMEOUT_MS) {
        delay(250);
        Serial.print('.');
    }
    Serial.println();

    if (WiFi.status() != WL_CONNECTED) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Net", "WiFi connect timeout, status=%d", (int)WiFi.status());
        return false;
    }

    Serial.printf("[backend] WiFi connected: ip=%s rssi=%d\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    bsp_selftest_report(BSP_SELFTEST_PASS, "Net", "IP %s RSSI %d",
                        WiFi.localIP().toString().c_str(), WiFi.RSSI());
    return true;
#else
    Serial.println("[backend] WiFi SSID configured: no");
    bsp_selftest_report(BSP_SELFTEST_WARN, "Net", "wifi_secret.h missing, backend probe skipped");
    return false;
#endif
}

static int http_get(const char* path, String* body, String* content_type, WiFiClientSecure& client)
{
    HTTPClient http;
    String url = String(BACKEND_BASE_URL) + path;
    Serial.printf("[backend] GET %s\n", url.c_str());
    if (!http.begin(client, url)) {
        Serial.println("[backend] HTTP begin failed");
        return -1;
    }

    const int status = http.GET();
    if (content_type) {
        *content_type = http.header("Content-Type");
    }
    if (body && status > 0) {
        *body = http.getString();
    }
    http.end();
    return status;
}

static void test_backend_http(void)
{
    if (!connect_probe_wifi()) {
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_OFF);
        return;
    }

    WiFiClientSecure client;
    client.setInsecure();

    String body;
    String content_type;
    int status = http_get("/health", &body, &content_type, client);
    Serial.printf("[backend] /health status=%d content-type=%s body=%s\n",
                  status, content_type.c_str(), body.c_str());
    bsp_selftest_report(status == 200 ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "Health", "HTTP %d", status);

    String resolve_path = String("/api/radio/resolve?id=") + RADIO_ID;
    body = "";
    content_type = "";
    status = http_get(resolve_path.c_str(), &body, &content_type, client);

    JsonDocument doc;
    DeserializationError json_err = deserializeJson(doc, body);
    const bool success = !json_err && doc["success"].is<bool>() && doc["success"].as<bool>();
    const char* name = !json_err && doc["name"].is<const char*>() ? doc["name"].as<const char*>() : "";
    const char* url = !json_err && doc["url"].is<const char*>() ? doc["url"].as<const char*>() : "";
    const bool proxied = !json_err && doc["proxied"].is<bool>() && doc["proxied"].as<bool>();

    Serial.printf("[backend] resolve status=%d success=%s name=%s url=%s proxied=%s\n",
                  status, success ? "true" : "false", name, url, proxied ? "true" : "false");
    bsp_selftest_report(status == 200 && success ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "Resolve", "HTTP %d success=%s proxied=%s",
                        status, success ? "true" : "false", proxied ? "true" : "false");

    HTTPClient stream_http;
    String stream_url = String(BACKEND_BASE_URL) + "/api/radio/stream?id=" + RADIO_ID;
    Serial.printf("[backend] GET %s\n", stream_url.c_str());
    if (!stream_http.begin(client, stream_url)) {
        bsp_selftest_report(BSP_SELFTEST_FAIL, "Stream", "HTTP begin failed");
        WiFi.disconnect(true, true);
        WiFi.mode(WIFI_OFF);
        return;
    }

    status = stream_http.GET();
    content_type = stream_http.header("Content-Type");
    uint8_t first_bytes[256];
    int bytes_read = 0;
    if (status > 0) {
        WiFiClient* stream = stream_http.getStreamPtr();
        const uint32_t start = millis();
        while (bytes_read == 0 && millis() - start < 5000) {
            bytes_read = stream->readBytes(first_bytes, sizeof(first_bytes));
        }
    }
    Serial.printf("[backend] stream status=%d content-type=%s first-bytes=%d\n",
                  status, content_type.c_str(), bytes_read);
    bsp_selftest_report(status == 200 && bytes_read > 0 ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "Stream", "HTTP %d %dB %s", status, bytes_read, content_type.c_str());

    stream_http.end();
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
}

/* 用户提供的 esptool 输出（COM14, MAC 20:9b:a9:73:fa:30）作为对照，
 * 不是本项判据 —— 判据是固件自己读到的值，两者对不上要报出来看，不能只信一边。 */
static void test_chip_identity(void)
{
    const bool is_esp32 = ESP.getChipModel() && strncmp(ESP.getChipModel(), "ESP32", 5) == 0;
    bsp_selftest_report(is_esp32 ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "Chip", "%s rev%d @ %dMHz, cores=%d",
                        ESP.getChipModel(), ESP.getChipRevision(),
                        ESP.getCpuFreqMHz(), ESP.getChipCores());
}

static void test_boot_button(void)
{
    pinMode(BSP_PIN_BTN_BOOT, INPUT_PULLUP);
    const int idle = digitalRead(BSP_PIN_BTN_BOOT);
    bsp_selftest_report(idle == HIGH ? BSP_SELFTEST_PASS : BSP_SELFTEST_WARN,
                        "BOOT", "GPIO%d idle=%d, press test in loop",
                        BSP_PIN_BTN_BOOT, idle);
}

/* 只测「Classic BT 栈能不能起来」，不做配对/连接 —— 那是下一轮 SPP/A2DP
 * 任务的事，需要真实音箱在场逐轮判读，不适合塞进无人值守的自检。 */
static void test_bt_classic_available(void)
{
    BluetoothSerial serial_bt;
    const bool ok = serial_bt.begin(BSP_BOARD_ID);
    bsp_selftest_report(ok ? BSP_SELFTEST_PASS : BSP_SELFTEST_FAIL,
                        "BT-Classic", "begin(\"%s\")=%s", BSP_BOARD_ID, ok ? "OK" : "FAIL");
    if (ok) serial_bt.end();
}

/* LED 是否真的点亮只能人眼判读，自检本身跑不出结论，先记 WARN 占位，
 * 上电后在 docs/bringup_log.md 里补一条实测结果。 */
static void test_led_blink(void)
{
    bsp_selftest_report(BSP_SELFTEST_WARN, "LED",
                        "GPIO%d toggling in loop, judge by eye and record in docs/bringup_log.md",
                        BSP_PIN_LED);
}

void bsp_selftest_board_specific(void)
{
    test_chip_identity();
    test_flash();
    test_boot_button();
    test_led_blink();
    test_wifi();
    test_backend_http();
    test_bt_classic_available();
}
