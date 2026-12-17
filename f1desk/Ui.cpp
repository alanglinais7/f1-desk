/* ============================================================================
 *  Ui - framework: header, alert banner, tab bar, F1 pages
 * ========================================================================== */
#include <time.h>

#include "BoardLvgl.h"
#include "Notify.h"
#include "Replay.h"
#include "Ui.h"

static lv_obj_t *g_screen    = nullptr;
static lv_obj_t *g_lblOra    = nullptr;
static lv_obj_t *g_lblWifi   = nullptr;
static lv_obj_t *g_banner    = nullptr;
static lv_obj_t *g_lblBanner = nullptr;
static lv_obj_t *g_sub[UI_F1_PAGINE]    = { nullptr };
static lv_obj_t *g_subLbl[UI_F1_PAGINE] = { nullptr };
static lv_obj_t *g_pagineF1[UI_F1_PAGINE] = { nullptr };

static uint8_t g_subF1 = PAG_NEXT;   /* start on the countdown */
static lv_obj_t *g_btnSetup = nullptr;

#if SHOW_TOUCH_DEBUG
static lv_obj_t *g_lblTouch = nullptr;
#endif

static const char *const SUB_F1[UI_F1_PAGINE] = { "NEXT", "LIVE", "MAP", "DRIVERS", "TEAMS", "LAST RACE", "REPLAYS" };

/* ---------------------------------------------------------------------------
 *  Shared helpers
 * ------------------------------------------------------------------------- */
lv_obj_t *uiCard(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h)
{
    lv_obj_t *c = lv_obj_create(parent);
    lv_obj_set_pos(c, x, y);
    lv_obj_set_size(c, w, h);
    lv_obj_set_style_bg_color(c, C_CARD, 0);
    lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(c, C_BORDER, 0);
    lv_obj_set_style_border_width(c, 1, 0);
    lv_obj_set_style_radius(c, 8, 0);
    lv_obj_set_style_pad_all(c, 8, 0);
    lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
    return c;
}

lv_obj_t *uiLabel(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    return l;
}

lv_obj_t *uiCol(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w,
                const lv_font_t *font, lv_color_t color, lv_text_align_t align)
{
    lv_obj_t *l = uiLabel(parent, "", font, color);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(l, align, 0);
    return l;
}

lv_obj_t *uiBox(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, lv_color_t color)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, color, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_set_style_radius(b, 3, 0);
    lv_obj_set_style_pad_all(b, 0, 0);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_CLICKABLE);
    return b;
}

void uiSetText(lv_obj_t *label, const char *txt)
{
    if (label == nullptr) return;
    const char *cur = lv_label_get_text(label);
    if (cur != nullptr && strcmp(cur, txt) == 0) return;
    lv_label_set_text(label, txt);
}

void uiSetColor(lv_obj_t *label, lv_color_t c)
{
    if (label == nullptr) return;
    if (lv_color_eq(lv_obj_get_style_text_color(label, LV_PART_MAIN), c)) return;
    lv_obj_set_style_text_color(label, c, 0);
}

void uiVisibile(lv_obj_t *obj, bool visibile)
{
    if (obj == nullptr) return;
    const bool nascosto = lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN);
    if (visibile && nascosto)        lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else if (!visibile && !nascosto) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void uiSetBg(lv_obj_t *obj, lv_color_t c)
{
    if (obj == nullptr) return;
    if (lv_color_eq(lv_obj_get_style_bg_color(obj, LV_PART_MAIN), c)) return;
    lv_obj_set_style_bg_color(obj, c, 0);
}

void uiSetFont(lv_obj_t *label, const lv_font_t *font)
{
    if (label == nullptr) return;
    if (lv_obj_get_style_text_font(label, LV_PART_MAIN) == font) return;
    lv_obj_set_style_text_font(label, font, 0);
}

/* ---------------------------------------------------------------------------
 *  Tabs
 * ------------------------------------------------------------------------- */
static void aggiornaSchede()
{
    for (uint8_t i = 0; i < UI_F1_PAGINE; ++i) {
        const bool attivo = i == g_subF1;
        lv_obj_set_style_bg_color(g_sub[i], attivo ? C_CARD2 : C_CARD, 0);
        lv_obj_set_style_border_color(g_sub[i], attivo ? C_ORANGE : C_BORDER, 0);
        lv_obj_set_style_border_width(g_sub[i], attivo ? 2 : 1, 0);
        lv_obj_set_style_text_color(g_subLbl[i], attivo ? C_TEXT : C_MUTED, 0);
        if (attivo) lv_obj_remove_flag(g_pagineF1[i], LV_OBJ_FLAG_HIDDEN);
        else        lv_obj_add_flag(g_pagineF1[i], LV_OBJ_FLAG_HIDDEN);
    }
}

static void aggiornaPagina(bool forza)
{
    switch (g_subF1) {
        case PAG_NEXT:   uiNextUpdate(forza);   break;
        case PAG_REPLAY: uiReplayUpdate(forza); break;
        default:         uiF1Update(g_subF1, forza); break;
    }
}

bool uiEMax(const char *tla) { return tla != nullptr && strcmp(tla, MAX_TLA) == 0; }

void uiVaiA(uint8_t pagina)
{
    if (pagina >= UI_F1_PAGINE) return;
    if (pagina != g_subF1) {
        g_subF1 = pagina;
        aggiornaSchede();
    }
    aggiornaPagina(true);
}

static void subEventCb(lv_event_t *e)
{
    const uint8_t i = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (i >= UI_F1_PAGINE || i == g_subF1) return;
    g_subF1 = i;
    aggiornaSchede();
    aggiornaPagina(true);
}

/* LIVE tab: red with a play symbol in a live session, purple during a replay */
static void aggiornaIndicatoriLive()
{
    bool f1Live = false, replay = false;
    if (dataLock(20)) {
        f1Live = g_f1live->connesso &&
                 (strcmp(g_f1live->stato, "Started") == 0 || strcmp(g_f1live->stato, "Aborted") == 0);
        replay = replayInCorso();
        dataUnlock();
    }
    const char *t = f1Live ? "LIVE " LV_SYMBOL_PLAY : (replay ? "LIVE " LV_SYMBOL_LOOP : "LIVE");
    uiSetText(g_subLbl[PAG_LIVE], t);
    uiSetColor(g_subLbl[PAG_LIVE], f1Live ? C_RED : (replay ? C_PURPLE : (g_subF1 == PAG_LIVE ? C_TEXT : C_MUTED)));
}

/* ---------------------------------------------------------------------------
 *  Header and banner
 * ------------------------------------------------------------------------- */
static void aggiornaHeader()
{
    char buf[64];
    struct tm t;
    if (getLocalTime(&t, 5)) {
        char h[12];
        fmtOra(mktime(&t), h, sizeof(h));
        static const char *const gg[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
        snprintf(buf, sizeof(buf), "%s %s", gg[t.tm_wday % 7], h);
    } else {
        snprintf(buf, sizeof(buf), "--:--");
    }
    uiSetText(g_lblOra, buf);
    uiSetText(g_lblWifi, getWifiStatusText());
}

static void aggiornaBanner()
{
    char testo[128];
    NotificaTipo tipo = NOT_INFO;
    if (notificaCorrente(testo, sizeof(testo), &tipo)) {
        lv_color_t sf = C_BLUE;
        switch (tipo) {
            case NOT_GOL: sf = C_GOLD;  break;
            case NOT_F1:  sf = C_F1RED; break;
            case NOT_OK:  sf = C_GREEN; break;
            default:      sf = C_BLUE;  break;
        }
        uiSetText(g_lblBanner, testo);
        uiSetBg(g_banner, sf);
        uiSetColor(g_lblBanner, tipo == NOT_F1 ? C_TEXT : C_DARK);
        uiSetFont(g_lblBanner, &lv_font_montserrat_16);
        return;
    }
    uiF1Stato(testo, sizeof(testo));
    uiSetText(g_lblBanner, testo);
    uiSetBg(g_banner, C_CARD);
    uiSetColor(g_lblBanner, C_MUTED);
    uiSetFont(g_lblBanner, &lv_font_montserrat_14);
}

static void tickCb(lv_timer_t *t)
{
    (void)t;

    /* standby: an alert turns the screen back on and, if it was off, shows the
     * page of the event (if it was on, the page is not changed under your fingers) */
    bool forza = false;
    uint8_t modo, sub;
    if (notifyPrendiSveglia(&modo, &sub)) {
        const bool eraSpento = !boardIsScreenOn();
        boardResetScreenTimeout();
        if (eraSpento && modo == 0 && sub < UI_F1_PAGINE && !uiSetupAperto()) {
            g_subF1 = sub;
            aggiornaSchede();
            forza = true;
            Serial.printf("[SCREEN] wake-up from alert -> F1 page %u\n", sub);
        }
    }

    /* with the screen off there is no need to redraw anything */
    static bool eraAcceso = true;
    const bool acceso = boardIsScreenOn();
    if (!acceso) {
        if (eraAcceso) Serial.println("[SCREEN] standby");
        eraAcceso = false;
        return;
    }
    if (!eraAcceso) {                                      /* just woken up */
        Serial.println("[SCREEN] on");
        eraAcceso = true;
        forza = true;
    }

    aggiornaHeader();
    aggiornaBanner();
    aggiornaIndicatoriLive();
    if (uiSetupAperto()) { uiSetupUpdate(); return; }
    aggiornaPagina(forza);
}

static void setupEventCb(lv_event_t *e)
{
    (void)e;
    uiSetupApri(false);
}

/* ---------------------------------------------------------------------------
 *  Build
 * ------------------------------------------------------------------------- */
static lv_obj_t *fascia(lv_coord_t y, lv_coord_t h, lv_color_t bg)
{
    lv_obj_t *o = lv_obj_create(g_screen);
    lv_obj_set_pos(o, 0, y);
    lv_obj_set_size(o, UI_W, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *bottone(lv_obj_t *parent, lv_coord_t x, lv_coord_t w, const char *txt,
                         const lv_font_t *font, lv_event_cb_t cb, uintptr_t dato, lv_obj_t **outLbl)
{
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_set_pos(b, x, UI_TAB_Y);
    lv_obj_set_size(b, w, UI_TAB_H);
    lv_obj_set_style_bg_color(b, C_CARD, 0);
    lv_obj_set_style_border_color(b, C_BORDER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_pad_all(b, 2, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)dato);
    lv_obj_t *l = uiLabel(b, txt, font, C_MUTED);
    lv_obj_center(l);
    if (outLbl != nullptr) *outLbl = l;
    return b;
}

void uiCreate()
{
    g_screen = lv_screen_active();
    lv_obj_set_style_bg_color(g_screen, C_BG, 0);
    lv_obj_set_style_bg_opa(g_screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(g_screen, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(g_screen, 0, 0);

    /* ---- header ---- */
    lv_obj_t *hdr = fascia(0, UI_HEADER_H, C_CARD);
    lv_obj_t *tit = uiLabel(hdr, "F1  " LV_SYMBOL_PLAY "  PIT WALL", &lv_font_montserrat_18, C_TEXT);
    lv_obj_align(tit, LV_ALIGN_LEFT_MID, 10, 0);

    /* settings: WiFi, time zone, night mode, updates */
    g_btnSetup = lv_button_create(hdr);
    lv_obj_set_size(g_btnSetup, 44, 32);
    lv_obj_align(g_btnSetup, LV_ALIGN_RIGHT_MID, -6, 0);
    lv_obj_set_style_bg_color(g_btnSetup, C_CARD2, 0);
    lv_obj_set_style_shadow_width(g_btnSetup, 0, 0);
    lv_obj_set_style_radius(g_btnSetup, 6, 0);
    lv_obj_set_ext_click_area(g_btnSetup, 8);
    lv_obj_add_event_cb(g_btnSetup, setupEventCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *ing = uiLabel(g_btnSetup, LV_SYMBOL_SETTINGS, &lv_font_montserrat_18, C_TEXT);
    lv_obj_center(ing);

    g_lblOra = uiLabel(hdr, "--:--", &lv_font_montserrat_20, C_ORANGE);
    lv_obj_align(g_lblOra, LV_ALIGN_CENTER, 0, 0);

    g_lblWifi = uiLabel(hdr, "starting", &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_width(g_lblWifi, 230);
    lv_label_set_long_mode(g_lblWifi, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(g_lblWifi, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(g_lblWifi, LV_ALIGN_RIGHT_MID, -58, 0);
#if SHOW_TOUCH_DEBUG
    g_lblTouch = uiLabel(hdr, "", &lv_font_montserrat_12, C_PURPLE);
    lv_obj_align(g_lblTouch, LV_ALIGN_CENTER, 130, 0);
#endif

    /* ---- banner ---- */
    g_banner = fascia(UI_BANNER_Y, UI_BANNER_H, C_CARD);
    g_lblBanner = uiLabel(g_banner, "Starting...", &lv_font_montserrat_14, C_MUTED);
    lv_obj_set_width(g_lblBanner, UI_W - 20);
    lv_label_set_long_mode(g_lblBanner, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_align(g_lblBanner, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(g_lblBanner);

    /* ---- tab bar: the F1 pages, evenly spread ---- */
    lv_obj_t *bar = fascia(UI_TABBAR_Y, UI_TABBAR_H, C_BG);
    const lv_coord_t w = (UI_INNER_W - (UI_F1_PAGINE - 1) * UI_TAB_GAP) / UI_F1_PAGINE;
    for (uint8_t i = 0; i < UI_F1_PAGINE; ++i) {
        g_sub[i] = bottone(bar, UI_PAD + i * (w + UI_TAB_GAP), w, SUB_F1[i],
                           &lv_font_montserrat_14, subEventCb, i, &g_subLbl[i]);
    }

    /* ---- pages ---- */
    for (uint8_t i = 0; i < UI_F1_PAGINE; ++i) {
        lv_obj_t *p = fascia(UI_CONTENT_Y, UI_CONTENT_H, C_BG);
        lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
        g_pagineF1[i] = p;
    }
    uiNextCreate(g_pagineF1[PAG_NEXT]);
    uiF1Create(g_pagineF1);
    uiReplayCreate(g_pagineF1[PAG_REPLAY]);
    uiSetupCreate();

    aggiornaSchede();
    aggiornaPagina(true);
    lv_timer_create(tickCb, 1000, nullptr);
}

void uiSetTouchDebug(const char *text)
{
#if SHOW_TOUCH_DEBUG
    if (g_lblTouch != nullptr) lv_label_set_text(g_lblTouch, text);
#else
    (void)text;
#endif
}
