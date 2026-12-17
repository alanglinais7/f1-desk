/* ============================================================================
 *  f1desk - F1 desk display on the Waveshare ESP32-S3-Touch-LCD-7 (800x480)
 *
 *  Standings, last race, next session and live timing (Jolpica +
 *  livetiming.formula1.com). Based on sport_p4 by Massimiliano Sandrin (MIT);
 *  football and audio removed.
 *
 *  Board: "ESP32S3 Dev Module", PSRAM OPI, Flash 16MB, partition scheme
 *  "16M Flash (3MB APP/9.9MB FATFS)", USB CDC On Boot disabled. Upload through
 *  the USB-C port marked UART, with the board's UART switch set to UART1.
 * ========================================================================== */
#include <Arduino.h>
#include <WiFi.h>
#include <time.h>
#include "esp_heap_caps.h"

#include "AppConfig.h"
#include "BoardLvgl.h"
#include "Clients.h"
#include "DataModel.h"
#include "Notify.h"
#include "Ui.h"
#include "Settings.h"

/* RSSI read once a minute, the last value is kept */
static void aggiornaStatoWifi()
{
    static int8_t   rssi = 0;
    static uint32_t ultimoRssi = 0;
    char text[80];
    if (WiFi.status() == WL_CONNECTED) {
        if (ultimoRssi == 0 || millis() - ultimoRssi >= 60000) {
            rssi = (int8_t)WiFi.RSSI();
            ultimoRssi = millis() | 1;
        }
        const IPAddress ip = WiFi.localIP();
        if (rssi != 0) snprintf(text, sizeof(text), "%s  %u.%u.%u.%u  %d dBm", WIFI_SSID, ip[0], ip[1], ip[2], ip[3], rssi);
        else           snprintf(text, sizeof(text), "%s  %u.%u.%u.%u", WIFI_SSID, ip[0], ip[1], ip[2], ip[3]);
    } else {
        snprintf(text, sizeof(text), "connecting to %s", WIFI_SSID);
    }
    setWifiStatusText(text);
}

static void connettiWifi()
{
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    Serial.printf("Connecting to %s\n", WIFI_SSID);
    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 30000) {
        setWifiStatusText("connecting WiFi...");
        delay(500);
        Serial.print('.');
    }
    Serial.println();
    aggiornaStatoWifi();
    Serial.printf("WiFi: %s\n", getWifiStatusText());

    /* local time with automatic daylight saving */
    configTzTime(TZ_DEFAULT, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    if (WiFi.status() == WL_CONNECTED) {
        struct tm t;
        for (uint8_t i = 0; i < 20 && !getLocalTime(&t, 500); ++i) delay(100);
    }
}

/* keeps an eye on the WiFi and updates the text in the header */
static void wifiTask(void *arg)
{
    (void)arg;
    while (true) {
        aggiornaStatoWifi();
        if (WiFi.status() != WL_CONNECTED) {
            WiFi.reconnect();
            vTaskDelay(pdMS_TO_TICKS(5000));
            continue;
        }
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== f1desk ===");

    initDataModel();
    impostazioniCarica();
    notifyInit();

    if (initBoardLvgl()) {
        const unsigned primaUi = (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        if (lvglLock(-1)) {
            uiCreate();
            lvglUnlock();
        }
        Serial.printf("[MEM] free internal RAM: %u before the UI, %u after\n", primaUi,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        Serial.printf("Touch: %s\n", boardTouchStatus());
    } else {
        Serial.println("Display/LVGL init failed");
    }

    impostazioniApplica();       /* saved brightness and standby */

    connettiWifi();

    xTaskCreatePinnedToCore(wifiTask,   "wifi",   4096,  nullptr, 1, nullptr, 0);
    /* stacks sized from the measured high-water marks (about 4.5 KB used each,
     * TLS included), with margin: internal RAM is what TLS needs most */
    xTaskCreatePinnedToCore(f1Task,     "f1",     8192,  nullptr, 1, nullptr, 0);
    xTaskCreatePinnedToCore(f1LiveTask, "f1live", 12288, nullptr, 2, nullptr, 0);
    webBegin();
}

void loop()
{
    /* serial command (115200): f = fake F1 alert (banner and wake-up test) */
    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (c == 'f') {
            notifySchermata(0, 0);
            notifica(NOT_F1, SND_COUNT, "TEST: F1  New leader");
        }
    }

    static uint32_t ultimo = 0;
    if (millis() - ultimo >= 60000) {
        ultimo = millis();
        Serial.printf("[MEM] free internal %u (largest %u, lowest ever %u), free PSRAM %u\n",
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        /* unused stack per task, to size the stacks */
        const char *nomi[] = { "wifi", "f1", "f1live", "lvgl", "loopTask" };
        for (const char *n : nomi) {
            TaskHandle_t h = xTaskGetHandle(n);
            if (h != nullptr) Serial.printf("[STACK] %s free %u\n", n, (unsigned)uxTaskGetStackHighWaterMark(h));
        }
    }
    delay(1000);
}
