/* ============================================================================
 *  f1desk - configuration
 *  Board: Waveshare ESP32-S3-Touch-LCD-7 (800x480, ST7262 RGB, GT911, CH422G).
 *  Display pins and timings live in the display library's board profile.
 * ========================================================================== */
#pragma once

#include <Arduino.h>

/* ---- Screen -------------------------------------------------------------- */
static constexpr uint16_t SCREEN_WIDTH  = 800;
static constexpr uint16_t SCREEN_HEIGHT = 480;

/* ---- WiFi ---------------------------------------------------------------- */
/* Development WiFi: copy secrets.example.h to secrets.h (git-ignored) and fill
 * it in. The on-screen setup will replace this before the gift. */
#if __has_include("secrets.h")
#include "secrets.h"
#else
static constexpr char WIFI_SSID[]     = "YOUR_NETWORK";
static constexpr char WIFI_PASSWORD[] = "YOUR_PASSWORD";
#endif

/* Default time zone (US Pacific, automatic daylight saving). POSIX TZ format.
 * The on-screen setup will let the owner choose. */
static constexpr char TZ_DEFAULT[] = "PST8PDT,M3.2.0,M11.1.0";

static constexpr uint32_t WEB_HTTP_TIMEOUT_MS = 12000;

/* ---- Football (ESPN, no API key) ------------------------------------------ */
static constexpr uint8_t CALCIO_COMP_COUNT = 6;
static const char *const CALCIO_SLUG[CALCIO_COMP_COUNT] = {
    "ita.1", "uefa.nations", "uefa.champions", "uefa.europa", "uefa.euro", "fifa.world",
};
static const char *const CALCIO_TAB[CALCIO_COMP_COUNT] = {
    "SERIE A", "NATIONS", "CHAMPIONS", "EUROPA L.", "EUROS", "WORLD CUP",
};
static const char *const CALCIO_NOME[CALCIO_COMP_COUNT] = {
    "Serie A", "UEFA Nations League", "UEFA Champions League",
    "UEFA Europa League", "UEFA European Championship", "FIFA World Cup",
};
/* Window of the matches shown: from 2 days ago to 7 days ahead
 * (a whole week also covers the international breaks).
 * If the window is empty (Euros/World Cup out of season) the matchday
 * ESPN considers "current" is shown: usually the last one played.          */
static constexpr int8_t   CALCIO_GIORNI_PRIMA       = 2;
static constexpr int8_t   CALCIO_GIORNI_DOPO        = 7;
static constexpr uint32_t CALCIO_LISTA_VISIBILE_MS  = 600000;   /* 10 min  */
static constexpr uint32_t CALCIO_LISTA_ALTRE_MS     = 3600000;  /* 60 min  */
static constexpr uint32_t CALCIO_LIVE_IDLE_MS       = 60000;    /* 60 s    */
static constexpr uint32_t CALCIO_LIVE_ATTIVO_MS     = 20000;    /* 20 s with matches in progress */
static constexpr uint32_t CALCIO_CLASSIFICA_MS      = 1800000;  /* 30 min  */
/* for how many ms the score stays highlighted after a goal */
static constexpr uint32_t CALCIO_GOL_EVIDENZA_MS    = 120000;

/* ---- Formula 1 ------------------------------------------------------------ */
/* Jolpica (formerly Ergast): standings, last race, calendar.
 * livetiming.formula1.com (SignalR Core, no login): real time.              */
static constexpr uint32_t F1_JOLPICA_MS        = 1800000;  /* 30 min          */
static constexpr uint32_t F1_JOLPICA_POSTGARA_MS = 600000; /* 10 min after a race */
static constexpr uint32_t F1_LIVE_CONTROLLO_MS = 600000;   /* outside sessions: every 10 min */
static constexpr uint32_t F1_LIVE_RETRY_MS     = 30000;    /* in session: retry every 30 s */
static constexpr uint32_t F1_LIVE_MARGINE_S    = 1800;     /* session window +-30 min */
static constexpr uint32_t F1_DELTA_POS_MS      = 15000;    /* overtaking arrows visible 15 s */

/* ---- Notifications -------------------------------------------------------- */
static constexpr uint32_t NOTIFICA_DURATA_MS = 20000;

/* ---- Screen saver -------------------------------------------------------- */
/* 0 = screen always on.
 * Wake-up: a tap (it only turns the screen back on, it presses nothing) or an
 * alert (goal, whistle, flag...), which also brings up the right screen.      */
static constexpr uint32_t SCREEN_TIMEOUT_MS = 120000;   /* standby after 2 minutes */

/* ---- Display: pins and timing ------------------------------------------- */
/* In the display library's board profile (BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7). */

/* ---- Orientation --------------------------------------------------------- */
static constexpr bool TOUCH_MIRROR_X     = false;
static constexpr bool TOUCH_MIRROR_Y     = false;
static constexpr bool TOUCH_SWAP_XY      = false;

/* 1 = show the touch coordinates in the header (diagnostics) */
#define SHOW_TOUCH_DEBUG 0
