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
 * it in. Used only until a network is saved from the on-screen setup, and left
 * out of release builds (-DF1DESK_NO_SECRETS). */
#if __has_include("secrets.h") && !defined(F1DESK_NO_SECRETS)
#include "secrets.h"
#else
static constexpr char WIFI_SSID[]     = "YOUR_NETWORK";
static constexpr char WIFI_PASSWORD[] = "YOUR_PASSWORD";
#endif

/* Firmware version: compared with the latest GitHub release (Ota.cpp).
 * Bump it for every release; tag the release "v" + this. */
#define FW_VERSION "1.0.1"
static constexpr char OTA_VERSION_URL[] = "https://github.com/alanglinais7/f1-desk/releases/latest/download/version.txt";
static constexpr char OTA_BIN_URL[]     = "https://github.com/alanglinais7/f1-desk/releases/latest/download/f1desk.bin";

static constexpr uint32_t WEB_HTTP_TIMEOUT_MS = 12000;

/* ---- Formula 1 ------------------------------------------------------------ */
/* Jolpica (formerly Ergast): standings, last race, calendar.
 * livetiming.formula1.com (SignalR Core, no login): real time.              */
static constexpr uint32_t F1_JOLPICA_MS        = 1800000;  /* 30 min          */
static constexpr uint32_t F1_JOLPICA_POSTGARA_MS = 600000; /* 10 min after a race */
static constexpr uint32_t F1_LIVE_CONTROLLO_MS = 600000;   /* outside sessions: every 10 min */
static constexpr uint32_t F1_LIVE_RETRY_MS     = 30000;    /* in session: retry every 30 s */
static constexpr uint32_t F1_LIVE_MARGINE_S    = 1800;     /* session window +-30 min */
static constexpr uint32_t F1_DELTA_POS_MS      = 15000;    /* overtaking arrows visible 15 s */

/* ---- Pages (tab order) ---------------------------------------------------- */
enum Pagina : uint8_t {
    PAG_NEXT = 0, PAG_LIVE, PAG_MAP, PAG_DRIVERS, PAG_TEAMS, PAG_RESULT, PAG_REPLAY, N_PAGINE
};

/* Max is highlighted everywhere by his driver code */
static constexpr char MAX_TLA[] = "VER";

/* ---- Notifications -------------------------------------------------------- */
static constexpr uint32_t NOTIFICA_DURATA_MS = 20000;

/* ---- Screen saver -------------------------------------------------------- */
/* 0 = screen always on.
 * Wake-up: a tap (it only turns the screen back on, it presses nothing) or an
 * alert (flag, leader...), which also brings up the right screen.            */
static constexpr uint32_t SCREEN_TIMEOUT_MS = 0;        /* desk display: always on (night mode aside) */

/* ---- Display: pins and timing ------------------------------------------- */
/* In the display library's board profile (BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7). */

/* ---- Orientation --------------------------------------------------------- */
static constexpr bool TOUCH_MIRROR_X     = false;
static constexpr bool TOUCH_MIRROR_Y     = false;
static constexpr bool TOUCH_SWAP_XY      = false;

/* 1 = show the touch coordinates in the header (diagnostics) */
#define SHOW_TOUCH_DEBUG 0
