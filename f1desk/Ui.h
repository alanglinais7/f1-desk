/* ============================================================================
 *  Ui - theme, geometry and screen API
 *
 *  GEOMETRY (800 x 480 screen):
 *
 *    header      y   0 ..  40    title, clock, WiFi
 *    banner      y  40 ..  64    alerts (flags, leader) or status line
 *    tab bar     y  64 .. 112    pages (Pagina in AppConfig.h), spread across the width
 *    content     y 112 .. 480    368 high, usable area 784 x 352 from (8,8)
 * ========================================================================== */
#pragma once

#include <lvgl.h>
#include "AppConfig.h"
#include "DataModel.h"

/* ---- geometry ------------------------------------------------------------- */
#define UI_W            800
#define UI_H            480
#define UI_HEADER_H     40
#define UI_BANNER_Y     40
#define UI_BANNER_H     24
#define UI_TABBAR_Y     (UI_BANNER_Y + UI_BANNER_H)     /* 64  */
#define UI_TABBAR_H     48
#define UI_CONTENT_Y    (UI_TABBAR_Y + UI_TABBAR_H)     /* 112 */
#define UI_CONTENT_H    (UI_H - UI_CONTENT_Y)           /* 368 */
#define UI_PAD          8
#define UI_INNER_W      (UI_W - 2 * UI_PAD)             /* 784 */
#define UI_INNER_H      (UI_CONTENT_H - 2 * UI_PAD)     /* 352 */

#define UI_TAB_Y        5
#define UI_TAB_H        38
#define UI_TAB_GAP      6

#define UI_F1_PAGINE    N_PAGINE

/* ---- palette -------------------------------------------------------------- */
#define C_BG        lv_color_hex(0x0D1117)
#define C_CARD      lv_color_hex(0x161B22)
#define C_CARD2     lv_color_hex(0x21262D)
#define C_BORDER    lv_color_hex(0x30363D)
#define C_ORANGE    lv_color_hex(0xF7931A)
#define C_GREEN     lv_color_hex(0x3FB950)
#define C_RED       lv_color_hex(0xF85149)
#define C_F1RED     lv_color_hex(0xE10600)
#define C_YELLOW    lv_color_hex(0xD29922)
#define C_GOLD      lv_color_hex(0xFFD33D)
#define C_BLUE      lv_color_hex(0x58A6FF)
#define C_CYAN      lv_color_hex(0x39D3E8)
#define C_PURPLE    lv_color_hex(0xBC8CFF)
#define C_TEXT      lv_color_hex(0xE6EDF3)
#define C_MUTED     lv_color_hex(0x8B949E)
#define C_DARK      lv_color_hex(0x0D1117)
/* Max's rows: Red Bull navy behind, gold text */
#define C_MAX_BG    lv_color_hex(0x1B2B5E)
#define C_MAX       lv_color_hex(0xFFD33D)

/* ---- shared helpers -------------------------------------------------------- */
lv_obj_t *uiCard(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h);
lv_obj_t *uiLabel(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color);
/* fixed-width label with alignment and "..." if the text does not fit */
lv_obj_t *uiCol(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                const lv_font_t *font, lv_color_t color, lv_text_align_t align);
/* coloured box (team bar, chip) */
lv_obj_t *uiBox(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, lv_color_t color);
/* changes the text only if different: avoids useless redraws */
void      uiSetText(lv_obj_t *label, const char *txt);
void      uiSetColor(lv_obj_t *label, lv_color_t c);
/* The display is drawn directly into the visible frame buffer, so every redraw
 * can be seen: these only touch the object (and invalidate it) on a real change. */
void      uiVisibile(lv_obj_t *obj, bool visibile);
void      uiSetBg(lv_obj_t *obj, lv_color_t c);
void      uiSetFont(lv_obj_t *label, const lv_font_t *font);
/* compound colour: S red, M yellow, H white, I green, W blue */
lv_color_t uiColoreGomma(char g);

/* ---- screens --------------------------------------------------------------- */
void uiF1Create(lv_obj_t *pagine[UI_F1_PAGINE]);
/* forza = true on tab change */
void uiF1Update(uint8_t pagina, bool forza);
/* status text for the banner when there are no alerts */
void uiF1Stato(char *out, size_t n);

/* countdown (NEXT) and replay picker (REPLAYS) */
void uiNextCreate(lv_obj_t *pagina);
void uiNextUpdate(bool forza);
void uiReplayCreate(lv_obj_t *pagina);
void uiReplayUpdate(bool forza);

/* setup screen (WiFi, time zone, clock, night mode, updates) */
void uiSetupCreate();
void uiSetupApri(bool primaVolta);
bool uiSetupAperto();
void uiSetupUpdate();

/* ---- framework -------------------------------------------------------------- */
void uiCreate();
void uiSetTouchDebug(const char *text);
/* shows a page (call with the LVGL lock held or from the LVGL task) */
void uiVaiA(uint8_t pagina);
/* true if the label text is Max's code */
bool uiEMax(const char *tla);
