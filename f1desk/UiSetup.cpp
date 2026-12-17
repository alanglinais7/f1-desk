/* ============================================================================
 *  UiSetup - setup screen over everything else (gear button in the header,
 *  and by itself at first boot): WiFi network and password with an on-screen
 *  keyboard, time zone, clock format, night mode, updates, reset.
 * ========================================================================== */
#include <Preferences.h>
#include <WiFi.h>

#include "BoardLvgl.h"
#include "Ota.h"
#include "Settings.h"
#include "Ui.h"
#include "WifiCtl.h"

static lv_obj_t *s_pan = nullptr;
static lv_obj_t *s_lista = nullptr, *s_scelta = nullptr, *s_pass = nullptr, *s_tastiera = nullptr;
static lv_obj_t *s_fuso = nullptr, *s_ora12 = nullptr, *s_notte = nullptr;
static lv_obj_t *s_stato = nullptr, *s_info = nullptr, *s_chiudi = nullptr, *s_btnMostra = nullptr;
static lv_obj_t *s_resetConferma = nullptr;
static char      s_ssid[33] = "";
static bool      s_primaVolta = false;
static bool      s_inAttesa = false;       /* waiting for the new network to connect */
static uint32_t  s_attesaMs = 0;
static uint32_t  s_connessoMs = 0;
static uint8_t   s_nRetiMostrate = 255;
static bool      s_scansionava = false;

bool uiSetupAperto() { return s_pan != nullptr && !lv_obj_has_flag(s_pan, LV_OBJ_FLAG_HIDDEN); }

static void chiudi()
{
    uiVisibile(s_tastiera, false);
    uiVisibile(s_pan, false);
    s_inAttesa = false;
}

static void chiudiCb(lv_event_t *e) { (void)e; chiudi(); }

static void scansiona()
{
    wifiRichiediScansione();
    s_nRetiMostrate = 255;
    s_scansionava = true;
}

static void rescanCb(lv_event_t *e) { (void)e; scansiona(); }

static void scegliRete(const char *ssid)
{
    snprintf(s_ssid, sizeof(s_ssid), "%s", ssid);
    char buf[64];
    snprintf(buf, sizeof(buf), LV_SYMBOL_WIFI "  %s", s_ssid);
    uiSetText(s_scelta, buf);
}

static void reteCb(lv_event_t *e)
{
    lv_obj_t *b = static_cast<lv_obj_t *>(lv_event_get_target(e));
    const char *ssid = lv_list_get_button_text(s_lista, b);
    if (ssid == nullptr) return;
    /* the button text is "<ssid>"; the strength is in a second label */
    scegliRete(ssid);
    lv_textarea_set_text(s_pass, "");
    lv_obj_add_state(s_pass, LV_STATE_FOCUSED);
    lv_keyboard_set_textarea(s_tastiera, s_pass);
    uiVisibile(s_tastiera, true);
}

static void passCb(lv_event_t *e)
{
    const lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_FOCUSED || c == LV_EVENT_CLICKED) {
        lv_keyboard_set_textarea(s_tastiera, s_pass);
        uiVisibile(s_tastiera, true);
    }
}

static void tastieraCb(lv_event_t *e)
{
    const lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_READY || c == LV_EVENT_CANCEL) {
        uiVisibile(s_tastiera, false);
        lv_obj_remove_state(s_pass, LV_STATE_FOCUSED);
    }
}

static void mostraCb(lv_event_t *e)
{
    (void)e;
    const bool nascosta = lv_textarea_get_password_mode(s_pass);
    lv_textarea_set_password_mode(s_pass, !nascosta);
    lv_label_set_text(lv_obj_get_child(s_btnMostra, 0), nascosta ? "Hide" : "Show");
}

static void salvaCb(lv_event_t *e)
{
    (void)e;
    Impostazioni &I = imp();
    const bool nuovaRete = s_ssid[0] != 0 && (strcmp(s_ssid, I.ssid) != 0 || strlen(lv_textarea_get_text(s_pass)) > 0);
    if (nuovaRete) {
        snprintf(I.ssid, sizeof(I.ssid), "%s", s_ssid);
        snprintf(I.password, sizeof(I.password), "%s", lv_textarea_get_text(s_pass));
    }
    I.fuso  = (uint8_t)lv_dropdown_get_selected(s_fuso);
    I.ora12 = lv_obj_has_state(s_ora12, LV_STATE_CHECKED);
    I.notte = lv_obj_has_state(s_notte, LV_STATE_CHECKED);
    impostazioniSalva();
    impostazioniApplica();
    uiVisibile(s_tastiera, false);
    if (nuovaRete) {
        char buf[80];
        snprintf(buf, sizeof(buf), "Connecting to %s...", I.ssid);
        uiSetText(s_stato, buf);
        uiSetColor(s_stato, C_TEXT);
        s_inAttesa = true;
        s_attesaMs = millis();
        s_connessoMs = 0;
        wifiRiconnetti();
    } else if (!wifiConfigurato()) {
        uiSetText(s_stato, "Pick a WiFi network first");
        uiSetColor(s_stato, C_YELLOW);
    } else {
        uiSetText(s_stato, "Saved");
        uiSetColor(s_stato, C_GREEN);
        if (!s_primaVolta) chiudi();
    }
}

static void fusoCb(lv_event_t *e)
{
    (void)e;
    /* suggest the usual clock format of the zone */
    const uint8_t f = (uint8_t)lv_dropdown_get_selected(s_fuso);
    if (f < N_FUSI) {
        if (FUSI[f].ora12) lv_obj_add_state(s_ora12, LV_STATE_CHECKED);
        else               lv_obj_remove_state(s_ora12, LV_STATE_CHECKED);
    }
}

static void aggiornamentoCb(lv_event_t *e) { (void)e; otaControllaOra(); }

static void resetCb(lv_event_t *e)
{
    (void)e;
    if (lv_obj_has_flag(s_resetConferma, LV_OBJ_FLAG_HIDDEN)) {
        uiVisibile(s_resetConferma, true);
        return;
    }
}

static void resetSiCb(lv_event_t *e)
{
    (void)e;
    /* forget WiFi and settings, keep nothing personal on the board */
    Preferences p;
    if (p.begin("f1desk", false)) { p.clear(); p.end(); }
    if (p.begin("f1cache", false)) { p.clear(); p.end(); }
    WiFi.disconnect(true, true);
    delay(300);
    ESP.restart();
}

static void resetNoCb(lv_event_t *e) { (void)e; uiVisibile(s_resetConferma, false); }

static lv_obj_t *etichetta(lv_obj_t *p, lv_coord_t x, lv_coord_t y, const char *t)
{
    lv_obj_t *l = uiLabel(p, t, &lv_font_montserrat_12, C_MUTED);
    lv_obj_set_pos(l, x, y);
    return l;
}

static lv_obj_t *bottone(lv_obj_t *p, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h, const char *t,
                         lv_color_t bg, lv_event_cb_t cb)
{
    lv_obj_t *b = lv_button_create(p);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_style_bg_color(b, bg, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *l = uiLabel(b, t, &lv_font_montserrat_16, C_TEXT);
    lv_obj_center(l);
    return b;
}

static lv_obj_t *interruttore(lv_obj_t *p, lv_coord_t x, lv_coord_t y, const char *t)
{
    lv_obj_t *s = lv_switch_create(p);
    lv_obj_set_pos(s, x, y);
    lv_obj_set_size(s, 56, 30);
    lv_obj_set_style_bg_color(s, C_ORANGE, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_t *l = uiLabel(p, t, &lv_font_montserrat_16, C_TEXT);
    lv_obj_set_pos(l, x + 66, y + 5);
    return s;
}

void uiSetupCreate()
{
    s_pan = lv_obj_create(lv_layer_top());
    lv_obj_set_pos(s_pan, 0, 0);
    lv_obj_set_size(s_pan, UI_W, UI_H);
    lv_obj_set_style_bg_color(s_pan, C_BG, 0);
    lv_obj_set_style_bg_opa(s_pan, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(s_pan, 0, 0);
    lv_obj_set_style_radius(s_pan, 0, 0);
    lv_obj_set_style_pad_all(s_pan, 0, 0);
    lv_obj_remove_flag(s_pan, LV_OBJ_FLAG_SCROLLABLE);

    /* header */
    lv_obj_t *h = uiBox(s_pan, 0, 0, UI_W, 44, C_CARD);
    lv_obj_set_style_radius(h, 0, 0);
    lv_obj_t *t = uiLabel(h, LV_SYMBOL_SETTINGS "  Setup", &lv_font_montserrat_20, C_TEXT);
    lv_obj_align(t, LV_ALIGN_LEFT_MID, 12, 0);
    s_info = uiLabel(h, "", &lv_font_montserrat_12, C_MUTED);
    lv_obj_align(s_info, LV_ALIGN_CENTER, 40, 0);
    s_chiudi = bottone(h, UI_W - 110, 5, 100, 34, LV_SYMBOL_CLOSE " Close", C_CARD2, chiudiCb);

    /* left: networks */
    etichetta(s_pan, 12, 54, "1.  PICK YOUR WIFI NETWORK (2.4 GHz)");
    s_lista = lv_list_create(s_pan);
    lv_obj_set_pos(s_lista, 10, 72);
    lv_obj_set_size(s_lista, 370, 300);
    lv_obj_set_style_bg_color(s_lista, C_CARD, 0);
    lv_obj_set_style_border_color(s_lista, C_BORDER, 0);
    lv_obj_set_style_text_font(s_lista, &lv_font_montserrat_16, 0);
    bottone(s_pan, 10, 380, 370, 40, LV_SYMBOL_REFRESH "  Scan again", C_CARD2, rescanCb);

    /* right: password, zone, options */
    const lv_coord_t x = 398;
    etichetta(s_pan, x, 54, "2.  PASSWORD");
    s_scelta = uiCol(s_pan, x + 120, 52, 270, &lv_font_montserrat_14, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_pass = lv_textarea_create(s_pan);
    lv_obj_set_pos(s_pass, x, 72);
    lv_obj_set_size(s_pass, 300, 44);
    lv_textarea_set_one_line(s_pass, true);
    lv_textarea_set_password_mode(s_pass, true);
    lv_textarea_set_placeholder_text(s_pass, "WiFi password");
    lv_textarea_set_max_length(s_pass, 64);
    lv_obj_set_style_text_font(s_pass, &lv_font_montserrat_18, 0);
    lv_obj_add_event_cb(s_pass, passCb, LV_EVENT_ALL, nullptr);
    s_btnMostra = bottone(s_pan, x + 308, 72, 82, 44, "Show", C_CARD2, mostraCb);

    etichetta(s_pan, x, 126, "3.  TIME ZONE");
    s_fuso = lv_dropdown_create(s_pan);
    lv_obj_set_pos(s_fuso, x, 144);
    lv_obj_set_size(s_fuso, 390, 42);
    String opzioni;
    for (uint8_t i = 0; i < N_FUSI; ++i) {
        if (i) opzioni += "\n";
        opzioni += FUSI[i].nome;
    }
    lv_dropdown_set_options(s_fuso, opzioni.c_str());
    lv_obj_set_style_text_font(s_fuso, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_font(lv_dropdown_get_list(s_fuso), &lv_font_montserrat_16, 0);
    lv_obj_add_event_cb(s_fuso, fusoCb, LV_EVENT_VALUE_CHANGED, nullptr);

    s_ora12 = interruttore(s_pan, x, 198, "12-hour clock");
    s_notte = interruttore(s_pan, x, 236, "Screen off 11 PM - 7 AM");

    bottone(s_pan, x, 280, 390, 48, LV_SYMBOL_OK "  Save and connect", C_F1RED, salvaCb);
    s_stato = uiCol(s_pan, x, 336, 390, &lv_font_montserrat_14, C_MUTED, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(s_stato, LV_LABEL_LONG_MODE_WRAP);

    bottone(s_pan, x, 380, 230, 40, LV_SYMBOL_DOWNLOAD "  Check for update", C_CARD2, aggiornamentoCb);
    bottone(s_pan, x + 240, 380, 150, 40, "Reset", C_CARD2, resetCb);
    etichetta(s_pan, 12, 432, "Live F1 data: Jolpica, OpenF1 and F1 live timing.  Not affiliated with Formula 1.");

    /* reset confirmation */
    s_resetConferma = uiBox(s_pan, 150, 140, 500, 200, C_CARD2);
    lv_obj_set_style_border_color(s_resetConferma, C_RED, 0);
    lv_obj_set_style_border_width(s_resetConferma, 2, 0);
    lv_obj_add_flag(s_resetConferma, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *rl = uiCol(s_resetConferma, 20, 20, 460, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(rl, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text(rl, "Forget the WiFi network and all settings, then restart?");
    bottone(s_resetConferma, 40, 120, 190, 50, "Yes, reset", C_F1RED, resetSiCb);
    bottone(s_resetConferma, 270, 120, 190, 50, "Cancel", C_CARD, resetNoCb);
    uiVisibile(s_resetConferma, false);

    /* keyboard, over the lower half while typing */
    s_tastiera = lv_keyboard_create(s_pan);
    lv_obj_set_size(s_tastiera, UI_W, 230);
    lv_obj_align(s_tastiera, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_text_font(s_tastiera, &lv_font_montserrat_18, 0);
    lv_obj_add_event_cb(s_tastiera, tastieraCb, LV_EVENT_ALL, nullptr);
    uiVisibile(s_tastiera, false);

    uiVisibile(s_pan, false);
}

void uiSetupApri(bool primaVolta)
{
    s_primaVolta = primaVolta;
    const Impostazioni &I = imp();
    lv_dropdown_set_selected(s_fuso, I.fuso);
    if (I.ora12) lv_obj_add_state(s_ora12, LV_STATE_CHECKED); else lv_obj_remove_state(s_ora12, LV_STATE_CHECKED);
    if (I.notte) lv_obj_add_state(s_notte, LV_STATE_CHECKED); else lv_obj_remove_state(s_notte, LV_STATE_CHECKED);
    lv_textarea_set_text(s_pass, "");
    scegliRete(I.ssid);
    if (I.ssid[0] == 0) uiSetText(s_scelta, "(pick a network)");
    uiSetText(s_stato, primaVolta ? "Welcome! Pick your WiFi network, type its password, then Save."
                                  : (wifiConnesso() ? "Connected" : "Not connected"));
    uiSetColor(s_stato, C_MUTED);
    uiVisibile(s_resetConferma, false);
    uiVisibile(s_tastiera, false);
    uiVisibile(s_pan, true);
    scansiona();
    uiSetupUpdate();
}

void uiSetupUpdate()
{
    if (!uiSetupAperto()) return;
    char buf[96];

    /* header: version, address and update state */
    char ota[64];
    otaStato(ota, sizeof(ota));
    if (wifiConnesso()) snprintf(buf, sizeof(buf), "v" FW_VERSION "   %s   %s", WiFi.localIP().toString().c_str(), ota);
    else                snprintf(buf, sizeof(buf), "v" FW_VERSION "   %s", ota);
    uiSetText(s_info, buf);

    /* the first time, it can only be closed once connected */
    uiVisibile(s_chiudi, !s_primaVolta || wifiConnesso());

    /* networks found */
    if (wifiScansioneInCorso()) {
        if (s_nRetiMostrate != 254) {
            lv_obj_clean(s_lista);
            lv_list_add_text(s_lista, "Scanning...");
            s_nRetiMostrate = 254;
        }
    } else if (s_scansionava || s_nRetiMostrate == 255) {
        s_scansionava = false;
        ReteTrovata reti[20];
        const uint8_t n = wifiRisultati(reti, 20);
        lv_obj_clean(s_lista);
        if (n == 0) lv_list_add_text(s_lista, "No networks found. Tap Scan again.");
        for (uint8_t i = 0; i < n; ++i) {
            const char *icona = reti[i].protetta ? LV_SYMBOL_WIFI : LV_SYMBOL_WARNING;
            lv_obj_t *b = lv_list_add_button(s_lista, icona, reti[i].ssid);
            lv_obj_set_style_bg_color(b, C_CARD, 0);
            lv_obj_set_style_text_color(b, C_TEXT, 0);
            lv_obj_add_event_cb(b, reteCb, LV_EVENT_CLICKED, nullptr);
        }
        s_nRetiMostrate = n;
    }

    /* result of a new connection */
    if (s_inAttesa) {
        if (wifiConnesso()) {
            if (s_connessoMs == 0) {
                s_connessoMs = millis();
                snprintf(buf, sizeof(buf), LV_SYMBOL_OK "  Connected to %s", imp().ssid);
                uiSetText(s_stato, buf);
                uiSetColor(s_stato, C_GREEN);
            } else if (millis() - s_connessoMs > 2500) {
                s_primaVolta = false;
                chiudi();
            }
        } else if (millis() - s_attesaMs > 25000) {
            s_inAttesa = false;
            uiSetText(s_stato, "Couldn't connect. Check the password, and that the network is 2.4 GHz.");
            uiSetColor(s_stato, C_RED);
        }
    }
}
