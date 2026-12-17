/* Bring-up test for the Waveshare ESP32-S3-Touch-LCD-7.
 *  - prints chip, flash and PSRAM sizes
 *  - draws colour bars (red, green, blue, white, grey, black, Red Bull navy)
 *  - draws a dot wherever you touch and prints the coordinates
 *  - toggles the backlight off/on once at start (CH422G check)
 */
#include <Arduino.h>
#include <esp_display_panel.hpp>
#include "esp_heap_caps.h"

using namespace esp_panel::board;
using namespace esp_panel::drivers;

static Board *board = nullptr;
static LCD *lcd = nullptr;
static Touch *touch = nullptr;
static constexpr int W = 800, H = 480;

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b)
{
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static void fillRect(int x, int y, int w, int h, uint16_t c)
{
    static uint16_t *line = nullptr;
    if (line == nullptr) line = (uint16_t *)heap_caps_malloc(W * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    for (int i = 0; i < w; ++i) line[i] = c;
    for (int r = 0; r < h; ++r) lcd->drawBitmap(x, y + r, w, 1, (const uint8_t *)line);
}

void setup()
{
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== bring-up: ESP32-S3-Touch-LCD-7 ===");
    Serial.printf("Chip %s rev %d, %d cores, %lu MHz\n", ESP.getChipModel(), ESP.getChipRevision(),
                  ESP.getChipCores(), (unsigned long)ESP.getCpuFreqMHz());
    Serial.printf("Flash %lu MB, PSRAM %lu KB (free %lu KB), internal free %lu KB\n",
                  (unsigned long)(ESP.getFlashChipSize() >> 20), (unsigned long)(ESP.getPsramSize() >> 10),
                  (unsigned long)(ESP.getFreePsram() >> 10),
                  (unsigned long)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10));

    board = new Board();
    board->init();
    if (!board->begin()) {
        Serial.println("Board begin FAILED");
        return;
    }
    lcd = board->getLCD();
    touch = board->getTouch();
    Serial.printf("LCD %s, touch %s\n", lcd ? "OK" : "missing", touch ? "OK" : "missing");

    const uint16_t bars[] = {rgb565(255, 0, 0), rgb565(0, 255, 0), rgb565(0, 0, 255), rgb565(255, 255, 255),
                             rgb565(128, 128, 128), rgb565(0, 0, 0), rgb565(0x1E, 0x41, 0x6E)};
    const int n = sizeof(bars) / sizeof(bars[0]);
    for (int i = 0; i < n; ++i) fillRect(i * W / n, 0, (i + 1) * W / n - i * W / n, H, bars[i]);
    Serial.println("Colour bars drawn: red, green, blue, white, grey, black, navy (left to right)");

    auto bl = board->getBacklight();
    if (bl != nullptr) {
        bl->off();
        delay(700);
        bl->on();
        Serial.println("Backlight blinked off/on");
    }
    Serial.printf("After init: internal free %lu KB, PSRAM free %lu KB\n",
                  (unsigned long)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >> 10),
                  (unsigned long)(ESP.getFreePsram() >> 10));
    Serial.println("Touch the screen: a yellow dot should follow your finger.");
}

void loop()
{
    if (touch == nullptr) { delay(1000); return; }
    TouchPoint p[1];
    if (touch->readPoints(p, 1, 0) > 0) {
        const int x = constrain(p[0].x, 3, W - 4), y = constrain(p[0].y, 3, H - 4);
        fillRect(x - 3, y - 3, 7, 7, rgb565(255, 210, 0));
        static uint32_t last = 0;
        if (millis() - last > 150) { Serial.printf("touch %d,%d\n", p[0].x, p[0].y); last = millis(); }
    }
    delay(15);
}
