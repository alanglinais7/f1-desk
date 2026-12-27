/* ============================================================================
 *  f1desk - F1 desk display on the Waveshare ESP32-S3-Touch-LCD-7 (800x480)
 *
 *  Countdown, standings, last race, live timing (Jolpica +
 *  livetiming.formula1.com) and replays of Max's 2026 wins (OpenF1).
 *  Based on sport_p4 by Massimiliano Sandrin (MIT), football and audio removed;
 *  replay data handling after af1-pit-wall (MIT).
 *
 *  Board: "ESP32S3 Dev Module", PSRAM OPI, Flash 16MB, partition scheme
 *  "16M Flash (3MB APP/9.9MB FATFS)", USB CDC On Boot disabled. Upload through
 *  the USB-C port marked UART, with the board's UART switch set to UART1.
 * ========================================================================== */
#include <Arduino.h>
#include <time.h>
#include "esp_heap_caps.h"

#include "AppConfig.h"
#include "BoardLvgl.h"
#include "Clients.h"
#include "DataModel.h"
#include "Notify.h"
#include "Ota.h"
#include "Replay.h"
#include "Settings.h"
#include "Ui.h"
#include "WifiCtl.h"

/* A new version from an update is confirmed by Ota.cpp after it has run for a
 * minute, instead of straight away by the core: a version that crashes at
 * boot is rolled back by the bootloader. */
extern "C" bool verifyRollbackLater() { return true; }

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.println();
    Serial.println("=== f1desk v" FW_VERSION " ===");

    initDataModel();
    reteInit();                  /* network mutex, before any task can use it */
    impostazioniCarica();
    notifyInit();
    f1CaricaCache();             /* last good standings: screens filled at once */

    if (initBoardLvgl()) {
        const unsigned primaUi = (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
        if (lvglLock(-1)) {
            uiCreate();
            /* first boot (or after a reset): straight to the WiFi setup */
            if (!wifiConfigurato()) uiSetupApri(true);
            lvglUnlock();
        }
        Serial.printf("[MEM] free internal RAM: %u before the UI, %u after\n", primaUi,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
        Serial.printf("Touch: %s\n", boardTouchStatus());
    } else {
        Serial.println("Display/LVGL init failed");
    }

    impostazioniApplica();       /* time zone, clock, night mode */
    wifiAvvia();

    xTaskCreatePinnedToCore(wifiTask,   "wifi",   4096,  nullptr, 1, nullptr, 0);
    /* stacks sized from the measured high-water marks (about 4.5 KB used each,
     * TLS included), with margin: internal RAM is what TLS needs most */
    xTaskCreatePinnedToCore(f1Task,     "f1",     8192,  nullptr, 1, nullptr, 0);
    xTaskCreatePinnedToCore(f1LiveTask, "f1live", 12288, nullptr, 2, nullptr, 0);
    xTaskCreatePinnedToCore(replayTask, "replay", 8192,  nullptr, 1, nullptr, 0);
    xTaskCreatePinnedToCore(otaTask,    "ota",    8192,  nullptr, 1, nullptr, 0);

    /* something to watch over the off-season: Max's last win, looping */
    replayAvvia(REPLAY_PREDEFINITA);
}

void loop()
{
    /* serial commands (115200): f = fake F1 alert, m = memory report */
    bool rapporto = false;
    while (Serial.available() > 0) {
        const int c = Serial.read();
        if (c == 'f') {
            notifySchermata(0, PAG_LIVE);
            notifica(NOT_F1, SND_COUNT, "TEST: F1  New leader");
        } else if (c == 'm') {
            rapporto = true;
        }
    }

    /* if the saved network can't be reached for 2 minutes after boot, open the
     * setup so a new one can be picked (e.g. the display moved house) */
    static bool setupAperto = false;
    if (!setupAperto && wifiConfigurato() && !wifiMaiConnesso() && wifiMsSenzaRete() > 120000) {
        setupAperto = true;
        if (lvglLock(500)) {
            if (!uiSetupAperto()) uiSetupApri(false);
            lvglUnlock();
        }
        notifica(NOT_INFO, SND_COUNT, "Can't reach %s - pick a WiFi network", imp().ssid);
    }

    static uint32_t ultimo = 0;
    if (rapporto || millis() - ultimo >= 60000) {
        ultimo = millis();
        Serial.printf("[MEM] free internal %u (largest %u, lowest ever %u), free PSRAM %u\n",
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        /* unused stack per task, to size the stacks */
        const char *nomi[] = { "wifi", "f1", "f1live", "replay", "ota", "lvgl", "loopTask" };
        for (const char *n : nomi) {
            TaskHandle_t h = xTaskGetHandle(n);
            if (h != nullptr) Serial.printf("[STACK] %s free %u\n", n, (unsigned)uxTaskGetStackHighWaterMark(h));
        }
    }
    delay(200);
}
