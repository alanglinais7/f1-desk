/* ============================================================================
 *  BoardLvgl - Waveshare ESP32-S3-Touch-LCD-7: RGB display (ST7262, 800x480),
 *  GT911 touch, CH422G expander (backlight on/off, touch reset) and the LVGL task.
 *
 *  The pins, timings and bounce buffer come from the display library's board
 *  profile (BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7, selected in
 *  esp_panel_board_supported_conf.h).
 *
 *  LVGL renders in DIRECT mode into the panel's two frame buffers in PSRAM:
 *  it draws only the areas that changed into the hidden buffer, then the two
 *  are swapped at the end of a frame, so a redraw is never seen half done
 *  (LVGL copies the changed areas across to keep both buffers equal). No
 *  internal RAM is used for drawing: it is kept for WiFi and TLS, which in
 *  this core can only allocate there. Fallbacks: one frame buffer (drawn in
 *  place), then PARTIAL mode with two small buffers.
 *
 *  Night mode: the backlight (on/off only on this board) goes off between the
 *  chosen hours, unless the screen was touched in the last minute.
 * ========================================================================== */
#include "BoardLvgl.h"

#include <Arduino.h>
#include <esp_display_panel.hpp>
#include <lvgl.h>
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "AppConfig.h"
#include "Ui.h"

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static Board             *g_board     = nullptr;
static LCD               *g_lcd       = nullptr;
static Touch             *g_touch     = nullptr;
static Backlight         *g_backlight = nullptr;
static SemaphoreHandle_t  g_lvglMutex = nullptr;
static TaskHandle_t       g_lvglTask  = nullptr;
static bool     g_lvglReady = false;
static char     g_touchStatus[72] = "Touch: NO";
static uint32_t g_lastActivityMs = 0;
static bool     g_screenOn = true;
static bool     g_attendiRilascio = false;  /* a touch woke the screen: ignore it until the finger lifts */
/* the backlight is on/off only on this board: "brightness" is kept for the
 * settings page and the API, but any value above 0 means on */
static volatile uint8_t  g_luminosita = 100;
static volatile uint32_t g_timeoutMs  = SCREEN_TIMEOUT_MS;
static volatile bool     g_notte      = false;
static volatile uint8_t  g_notteDa    = 23;
static volatile uint8_t  g_notteA     = 7;
static constexpr uint32_t NOTTE_SVEGLIA_MS = 60000;   /* a tap at night: on for a minute */

static constexpr uint32_t DRAW_BUF_LINES = 20;     /* 800 x 20 x 2 bytes = 32 KB each */

static uint32_t lvTickMillis() { return millis(); }

static void backlightOn(bool on)
{
    if (g_backlight == nullptr) return;
    if (on) g_backlight->on();
    else    g_backlight->off();
}

static void setScreenOn(bool on)
{
    if (g_screenOn == on) return;
    g_screenOn = on;
    backlightOn(on);
}

static bool g_direct = false;
static bool g_doppio = false;

/* diagnostics: redraw counts and the bounding box of redrawn areas,
 * printed every 2 s while anything is being redrawn */
#define FLUSH_DEBUG 0
#if FLUSH_DEBUG
static uint32_t g_dbgN = 0, g_dbgT0 = 0;
static lv_area_t g_dbgBox = {0, 0, -1, -1};
static void flushDebug(const lv_area_t *a)
{
    if (g_dbgN == 0) g_dbgBox = *a;
    else {
        g_dbgBox.x1 = LV_MIN(g_dbgBox.x1, a->x1); g_dbgBox.y1 = LV_MIN(g_dbgBox.y1, a->y1);
        g_dbgBox.x2 = LV_MAX(g_dbgBox.x2, a->x2); g_dbgBox.y2 = LV_MAX(g_dbgBox.y2, a->y2);
    }
    g_dbgN++;
    if (millis() - g_dbgT0 >= 2000) {
        Serial.printf("[FLUSH] %lu areas in 2 s, box (%d,%d)-(%d,%d), last (%d,%d)-(%d,%d)\n",
                      (unsigned long)g_dbgN, (int)g_dbgBox.x1, (int)g_dbgBox.y1, (int)g_dbgBox.x2, (int)g_dbgBox.y2,
                      (int)a->x1, (int)a->y1, (int)a->x2, (int)a->y2);
        g_dbgN = 0;
        g_dbgT0 = millis();
    }
}
#endif

static void lvFlushCb(lv_display_t *disp, const lv_area_t *area, uint8_t *pxMap)
{
#if FLUSH_DEBUG
    flushDebug(area);
#endif
    /* two frame buffers: show the one LVGL just finished, wait for the end of
     * the frame being scanned, then LVGL may draw into the other one */
    if (g_doppio) {
        if (lv_display_flush_is_last(disp)) {
            ulTaskNotifyValueClear(nullptr, ULONG_MAX);
            g_lcd->switchFrameBufferTo(pxMap);
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        }
        lv_display_flush_ready(disp);
        return;
    }
    /* DIRECT mode: LVGL already drew into the frame buffer the panel scans out */
    if (!g_direct && g_lcd != nullptr) {
        g_lcd->drawBitmap(area->x1, area->y1,
                          area->x2 - area->x1 + 1, area->y2 - area->y1 + 1, pxMap);
    }
    lv_display_flush_ready(disp);
}

static void lvTouchReadCb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->state = LV_INDEV_STATE_RELEASED;
    if (g_touch == nullptr) return;

    TouchPoint points[1];
    if (g_touch->readPoints(points, 1, 0) <= 0) {
        g_attendiRilascio = false;
        return;
    }

    int32_t x = points[0].x;
    int32_t y = points[0].y;
    if (TOUCH_SWAP_XY)  { const int32_t t = x; x = y; y = t; }
    if (TOUCH_MIRROR_X) x = SCREEN_WIDTH  - 1 - x;
    if (TOUCH_MIRROR_Y) y = SCREEN_HEIGHT - 1 - y;
    x = constrain(x, 0, SCREEN_WIDTH  - 1);
    y = constrain(y, 0, SCREEN_HEIGHT - 1);

    /* Touch with the screen off: it only wakes up, it does not navigate. The
     * wake tap is ignored (reported as released) until the finger lifts, so
     * nothing under it gets pressed or clicked */
    g_lastActivityMs = millis();
    if (!g_screenOn) {
        setScreenOn(true);
        g_attendiRilascio = true;
    }
    if (g_attendiRilascio) return;

    data->state   = LV_INDEV_STATE_PRESSED;
    data->point.x = (int16_t)x;
    data->point.y = (int16_t)y;

#if SHOW_TOUCH_DEBUG
    char t[48];
    snprintf(t, sizeof(t), "T %ld,%ld", (long)x, (long)y);
    uiSetTouchDebug(t);
#endif
}

static IRAM_ATTR bool lcdRefreshFinishCb(void *userData)
{
    TaskHandle_t task = static_cast<TaskHandle_t>(userData);
    if (task == nullptr) return false;
    BaseType_t needYield = pdFALSE;
    vTaskNotifyGiveFromISR(task, &needYield);
    return needYield == pdTRUE;
}

/* true between the night hours (local time), when night mode is on */
static bool eNotte()
{
    if (!g_notte || g_notteDa == g_notteA) return false;
    const time_t ora = time(nullptr);
    if (ora < 1700000000) return false;                  /* clock not set yet */
    struct tm t;
    localtime_r(&ora, &t);
    const uint8_t h = (uint8_t)t.tm_hour;
    return g_notteDa < g_notteA ? (h >= g_notteDa && h < g_notteA)
                                : (h >= g_notteDa || h < g_notteA);
}

/* screen on or off: standby timeout and night mode */
static void gestisciSchermo()
{
    const uint32_t inattivo = millis() - g_lastActivityMs;
    bool acceso = true;
    if (g_timeoutMs > 0 && inattivo >= g_timeoutMs) acceso = false;
    if (eNotte() && inattivo >= NOTTE_SVEGLIA_MS) acceso = false;
    if (acceso != g_screenOn) setScreenOn(acceso);
}

static void lvglTask(void *arg)
{
    (void)arg;
    uint32_t ultimoControllo = 0;
    while (true) {
        uint32_t waitMs = 10;
        if (g_lvglMutex != nullptr && xSemaphoreTakeRecursive(g_lvglMutex, portMAX_DELAY) == pdTRUE) {
            waitMs = lv_timer_handler();
            if (millis() - ultimoControllo >= 500) {
                ultimoControllo = millis();
                gestisciSchermo();
            }
            xSemaphoreGiveRecursive(g_lvglMutex);
        }
        waitMs = constrain(waitMs, 10U, 50U);
        vTaskDelay(pdMS_TO_TICKS(waitMs));
    }
}

static void *allocDrawBuffer(size_t bytes)
{
    void *p = heap_caps_malloc(bytes, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT);
    if (p == nullptr) p = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p;
}

bool initBoardLvgl()
{
    Serial.println("Init display Waveshare ESP32-S3-Touch-LCD-7");

    g_board = new Board();
    g_board->init();
    /* two frame buffers in PSRAM for tear-free drawing (must be set before begin) */
    if (g_board->getLCD() != nullptr) g_board->getLCD()->configFrameBufferNumber(2);
    if (!g_board->begin()) {
        Serial.println("Board begin failed");
        return false;
    }
    g_lcd       = g_board->getLCD();
    g_touch     = g_board->getTouch();
    g_backlight = g_board->getBacklight();
    if (g_lcd == nullptr) {
        Serial.println("LCD not available");
        return false;
    }
    snprintf(g_touchStatus, sizeof(g_touchStatus), g_touch != nullptr ? "Touch OK (GT911)" : "Touch: NO");
    backlightOn(true);

    lv_init();
    lv_tick_set_cb(lvTickMillis);

    /* recursive: LVGL event callbacks run inside lv_timer_handler() with the
     * lock held, and some of them call code that takes the lock again
     * (e.g. impostazioniApplica() from the Setup screen) */
    g_lvglMutex = xSemaphoreCreateRecursiveMutex();
    if (g_lvglMutex == nullptr) return false;

    lv_display_t *display = lv_display_create(SCREEN_WIDTH, SCREEN_HEIGHT);
    if (display == nullptr) return false;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_flush_cb(display, lvFlushCb);
    lv_timer_set_period(lv_display_get_refr_timer(display), 33);

    void *fb  = g_lcd->getFrameBufferByIndex(0);
    void *fb1 = g_lcd->getFrameBufferByIndex(1);
    const size_t fbBytes = (size_t)SCREEN_WIDTH * SCREEN_HEIGHT * sizeof(uint16_t);
    if (fb != nullptr && fb1 != nullptr && fb1 != fb) {
        g_direct = true;
        g_doppio = true;
        lv_display_set_buffers(display, fb, fb1, fbBytes, LV_DISPLAY_RENDER_MODE_DIRECT);
        Serial.println("LVGL: direct mode, two frame buffers");
    } else if (fb != nullptr) {
        g_direct = true;
        lv_display_set_buffers(display, fb, nullptr, fbBytes, LV_DISPLAY_RENDER_MODE_DIRECT);
        Serial.println("LVGL: direct mode into the panel frame buffer");
    } else {
        const size_t bufBytes = (size_t)SCREEN_WIDTH * DRAW_BUF_LINES * sizeof(uint16_t);
        void *buf1 = allocDrawBuffer(bufBytes);
        void *buf2 = allocDrawBuffer(bufBytes);
        if (buf1 == nullptr || buf2 == nullptr) {
            Serial.println("LVGL buffer allocation failed");
            return false;
        }
        lv_display_set_buffers(display, buf1, buf2, bufBytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
        Serial.println("LVGL: partial mode (no frame buffer available)");
    }

    if (g_touch != nullptr) {
        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_display(indev, display);
        lv_indev_set_read_cb(indev, lvTouchReadCb);
    }

    g_lvglReady = true;
    g_lastActivityMs = millis();
    if (xTaskCreatePinnedToCore(lvglTask, "lvgl", 8192, nullptr, 3, &g_lvglTask, ARDUINO_RUNNING_CORE) != pdPASS) {
        Serial.println("LVGL task creation failed");
        return false;
    }
    if (g_doppio) g_lcd->attachRefreshFinishCallback(lcdRefreshFinishCb, g_lvglTask);
    return true;
}

bool lvglLock(int timeoutMs)
{
    if (g_lvglMutex == nullptr) return false;
    const TickType_t ticks = timeoutMs < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeoutMs);
    return xSemaphoreTakeRecursive(g_lvglMutex, ticks) == pdTRUE;
}

void lvglUnlock()
{
    if (g_lvglMutex != nullptr) xSemaphoreGiveRecursive(g_lvglMutex);
}

bool        isLvglReady()       { return g_lvglReady; }
bool        boardTouchReady()   { return g_touch != nullptr; }
const char *boardTouchStatus()  { return g_touchStatus; }
bool        boardIsScreenOn()   { return g_screenOn; }

void boardResetScreenTimeout()
{
    g_lastActivityMs = millis();
    if (!g_screenOn) setScreenOn(true);
}

/* call with the LVGL lock taken (or from the LVGL task) */
void boardSetBrightness(uint8_t percent)
{
    if (percent < 5) percent = 5;
    if (percent > 100) percent = 100;
    g_luminosita = percent;
    if (g_screenOn) backlightOn(true);
}

uint8_t boardGetBrightness() { return g_luminosita; }

void boardSetScreenTimeoutMs(uint32_t ms)
{
    g_timeoutMs = ms;
    g_lastActivityMs = millis();
}

uint32_t boardGetScreenTimeoutMs() { return g_timeoutMs; }

void boardSetNightMode(bool on, uint8_t daOra, uint8_t aOra)
{
    g_notte = on;
    g_notteDa = daOra % 24;
    g_notteA = aOra % 24;
}

bool boardIsNight() { return eNotte(); }
