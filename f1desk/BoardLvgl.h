/* ============================================================================
 *  BoardLvgl - RGB display (ESP32-S3-Touch-LCD-7), GT911 touch and LVGL task
 * ========================================================================== */
#pragma once

#include <Arduino.h>

bool        initBoardLvgl();
bool        lvglLock(int timeoutMs);
void        lvglUnlock();
bool        isLvglReady();
bool        boardTouchReady();
const char *boardTouchStatus();
void        boardResetScreenTimeout();
bool        boardIsScreenOn();

/* brightness 5..100 % and standby (0 = never), adjustable at runtime */
void        boardSetBrightness(uint8_t percent);
uint8_t     boardGetBrightness();
void        boardSetScreenTimeoutMs(uint32_t ms);
uint32_t    boardGetScreenTimeoutMs();
/* backlight off between daOra and aOra (local hours) unless touched recently */
void        boardSetNightMode(bool on, uint8_t daOra, uint8_t aOra);
bool        boardIsNight();
