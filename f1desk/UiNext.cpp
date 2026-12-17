/* ============================================================================
 *  UiNext - NEXT page: countdown to the next session, the weekend's schedule
 *  in local time, and Max's season card.
 * ========================================================================== */
#include "Ui.h"
#include "BoardLvgl.h"
#include "Replay.h"
#include "esp_heap_caps.h"

static lv_obj_t *s_tit = nullptr, *s_evento = nullptr, *s_luogo = nullptr;
static lv_obj_t *s_box[4] = { nullptr }, *s_num[4] = { nullptr }, *s_unita[4] = { nullptr };
static lv_obj_t *s_liveOra = nullptr;
static lv_obj_t *s_progTit = nullptr;
static lv_obj_t *s_progNome[6] = { nullptr }, *s_progGiorno[6] = { nullptr }, *s_progOra[6] = { nullptr };
static lv_obj_t *s_maxNum = nullptr, *s_maxPos = nullptr, *s_maxPunti = nullptr, *s_maxVitt = nullptr;
static lv_obj_t *s_maxStag = nullptr, *s_maxUltima = nullptr;
static F1Dati   *s_D = nullptr;
static uint32_t  s_ver = 0xFFFFFFFF;

static void vaiReplayCb(lv_event_t *e)
{
    (void)e;
    uiVaiA(PAG_REPLAY);
}

static void vaiLiveCb(lv_event_t *e)
{
    (void)e;
    uiVaiA(PAG_LIVE);
}

void uiNextCreate(lv_obj_t *pg)
{
    s_D = static_cast<F1Dati *>(heap_caps_calloc(1, sizeof(F1Dati), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));

    /* ---- countdown card ---- */
    lv_obj_t *c = uiCard(pg, UI_PAD, UI_PAD, 508, UI_INNER_H);
    lv_obj_set_style_pad_all(c, 10, 0);
    s_tit   = uiCol(c, 0, 0, 480, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    s_evento = uiCol(c, 0, 16, 480, &lv_font_montserrat_28, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_luogo = uiCol(c, 0, 52, 480, &lv_font_montserrat_16, C_MUTED, LV_TEXT_ALIGN_LEFT);

    static const char *const UNITA[4] = { "DAYS", "HOURS", "MIN", "SEC" };
    for (uint8_t i = 0; i < 4; ++i) {
        s_box[i] = uiBox(c, i * 122, 82, 112, 88, C_CARD2);
        lv_obj_set_style_radius(s_box[i], 8, 0);
        s_num[i] = uiCol(s_box[i], 0, 8, 112, &lv_font_montserrat_48, C_ORANGE, LV_TEXT_ALIGN_CENTER);
        s_unita[i] = uiCol(s_box[i], 0, 64, 112, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_CENTER);
        uiSetText(s_unita[i], UNITA[i]);
    }
    /* a session is running: replaces the countdown */
    s_liveOra = lv_button_create(c);
    lv_obj_set_pos(s_liveOra, 0, 82);
    lv_obj_set_size(s_liveOra, 478, 88);
    lv_obj_set_style_bg_color(s_liveOra, C_F1RED, 0);
    lv_obj_set_style_shadow_width(s_liveOra, 0, 0);
    lv_obj_set_style_radius(s_liveOra, 8, 0);
    lv_obj_add_event_cb(s_liveOra, vaiLiveCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *l = uiLabel(s_liveOra, LV_SYMBOL_PLAY "  LIVE NOW  -  tap to watch", &lv_font_montserrat_24, C_TEXT);
    lv_obj_center(l);
    uiVisibile(s_liveOra, false);

    s_progTit = uiCol(c, 0, 184, 480, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    for (uint8_t i = 0; i < 6; ++i) {
        const lv_coord_t y = 204 + i * 22;
        s_progNome[i]   = uiCol(c, 0,   y, 190, &lv_font_montserrat_16, C_TEXT,  LV_TEXT_ALIGN_LEFT);
        s_progGiorno[i] = uiCol(c, 196, y, 150, &lv_font_montserrat_16, C_MUTED, LV_TEXT_ALIGN_LEFT);
        s_progOra[i]    = uiCol(c, 350, y, 128, &lv_font_montserrat_16, C_TEXT,  LV_TEXT_ALIGN_RIGHT);
    }

    /* ---- Max's card ---- */
    lv_obj_t *m = uiCard(pg, UI_PAD + 516, UI_PAD, UI_INNER_W - 516, UI_INNER_H);
    lv_obj_set_style_bg_color(m, C_MAX_BG, 0);
    lv_obj_set_style_border_color(m, C_MAX, 0);
    lv_obj_set_style_pad_all(m, 10, 0);
    const lv_coord_t w = UI_INNER_W - 516 - 22;
    uiCol(m, 0, 0, w, &lv_font_montserrat_20, C_MAX, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(lv_obj_get_child(m, 0), "MAX VERSTAPPEN");
    s_maxNum  = uiCol(m, 0, 28, w, &lv_font_montserrat_14, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_maxStag = uiCol(m, 0, 60, w, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    s_maxPos  = uiCol(m, 0, 74, w, &lv_font_montserrat_48, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_maxPunti = uiCol(m, 0, 132, w, &lv_font_montserrat_22, C_ORANGE, LV_TEXT_ALIGN_LEFT);
    s_maxVitt = uiCol(m, 0, 162, w, &lv_font_montserrat_16, C_TEXT, LV_TEXT_ALIGN_LEFT);
    lv_obj_t *t = uiCol(m, 0, 196, w, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(t, "LAST RACE");
    s_maxUltima = uiCol(m, 0, 212, w, &lv_font_montserrat_14, C_TEXT, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(s_maxUltima, LV_LABEL_LONG_MODE_WRAP);

    lv_obj_t *b = lv_button_create(m);
    lv_obj_set_size(b, w, 46);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(b, C_F1RED, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_add_event_cb(b, vaiReplayCb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *bl = uiLabel(b, LV_SYMBOL_PLAY "  Watch Max's wins", &lv_font_montserrat_16, C_TEXT);
    lv_obj_center(bl);
}

/* the session to count down to, or the one running now */
static int sessioneProssima(const F1Dati &d, time_t ora, bool *inCorso)
{
    *inCorso = false;
    for (uint8_t i = 0; i < d.nSessioni; ++i) {
        const F1Sessione &s = d.sessioni[i];
        const time_t durata = s.durataMin ? (time_t)s.durataMin * 60 : (strcmp(s.nome, "RACE") == 0 ? 7200 : 3600);
        if (ora >= s.inizio && ora < s.inizio + durata) { *inCorso = true; return i; }
        if (s.inizio > ora) return i;
    }
    return -1;
}

static void aggiornaMax(const F1Dati &d)
{
    char buf[96];
    const F1PilotaClass *p = nullptr;
    for (uint8_t i = 0; i < d.nPiloti; ++i) if (uiEMax(d.piloti[i].codice)) p = &d.piloti[i];

    /* race number from the timing feed (he may change it), 3 in 2026 */
    char num[4] = "3";
    if (dataLock(20)) {
        for (uint8_t i = 0; i < g_f1live->n; ++i) {
            if (uiEMax(g_f1live->p[i].tla) && g_f1live->p[i].num[0]) snprintf(num, sizeof(num), "%s", g_f1live->p[i].num);
        }
        dataUnlock();
    }
    snprintf(buf, sizeof(buf), "#%s   %s", num, p ? p->team : "Red Bull Racing");
    uiSetText(s_maxNum, buf);

    if (p == nullptr) {
        uiSetText(s_maxStag, "CHAMPIONSHIP");
        uiSetText(s_maxPos, "--");
        uiSetText(s_maxPunti, "waiting for data");
        uiSetText(s_maxVitt, "");
    } else {
        snprintf(buf, sizeof(buf), "%s CHAMPIONSHIP", d.stagione);
        uiSetText(s_maxStag, buf);
        snprintf(buf, sizeof(buf), "P%u", p->pos);
        uiSetText(s_maxPos, buf);
        if (p->punti == (float)(int)p->punti) snprintf(buf, sizeof(buf), "%d points", (int)p->punti);
        else                                  snprintf(buf, sizeof(buf), "%.1f points", p->punti);
        uiSetText(s_maxPunti, buf);
        snprintf(buf, sizeof(buf), "%u win%s", p->vittorie, p->vittorie == 1 ? "" : "s");
        uiSetText(s_maxVitt, buf);
    }

    buf[0] = 0;
    for (uint8_t i = 0; i < d.nRis; ++i) {
        const F1Risultato &x = d.ris[i];
        if (!uiEMax(x.codice)) continue;
        if (x.pos == 1) snprintf(buf, sizeof(buf), "%s:  WON from P%u", d.garaNome, x.griglia);
        else            snprintf(buf, sizeof(buf), "%s:  P%u (started P%u)", d.garaNome, x.pos, x.griglia);
    }
    uiSetText(s_maxUltima, buf[0] ? buf : "--");
}

void uiNextUpdate(bool forza)
{
    if (s_D == nullptr) return;
    bool nuovi = false;
    if (dataLock(30)) {
        if (forza || g_f1->versione != s_ver) {
            memcpy(s_D, g_f1, sizeof(F1Dati));
            s_ver = g_f1->versione;
            nuovi = true;
        }
        dataUnlock();
    }
    const F1Dati &d = *s_D;
    const time_t ora = time(nullptr);
    char buf[96];

    if (nuovi) {
        aggiornaMax(d);
        if (d.prossimoNome[0]) {
            uiSetText(s_evento, d.prossimoNome);
            uiSetText(s_luogo, d.prossimoLuogo);
            uiSetText(s_progTit, d.prossimoStimato ? "SCHEDULE  (your time, approximate until F1 confirms)"
                                                   : "SCHEDULE  (your time)");
        } else {
            uiSetText(s_evento, d.nPiloti ? "Season schedule coming soon" : "Waiting for data...");
            uiSetText(s_luogo, "");
            uiSetText(s_progTit, "");
        }
        for (uint8_t i = 0; i < 6; ++i) {
            if (i >= d.nSessioni) {
                uiSetText(s_progNome[i], ""); uiSetText(s_progGiorno[i], ""); uiSetText(s_progOra[i], "");
                continue;
            }
            const F1Sessione &s = d.sessioni[i];
            /* "RACE" comes from Jolpica in capitals: show it as a name */
            uiSetText(s_progNome[i], strcmp(s.nome, "RACE") == 0 ? "Race" : s.nome);
            fmtGiorno(s.inizio, buf, sizeof(buf));
            uiSetText(s_progGiorno[i], buf);
            fmtOra(s.inizio, buf, sizeof(buf));
            uiSetText(s_progOra[i], buf);
        }
    }

    /* ---- countdown, every second ---- */
    bool inCorso = false;
    const int k = orologioValido() ? sessioneProssima(d, ora, &inCorso) : -1;
    for (uint8_t i = 0; i < 6; ++i) {
        const bool questa = (int)i == k;
        uiSetColor(s_progNome[i], questa ? C_ORANGE : C_TEXT);
    }
    if (inCorso) {
        snprintf(buf, sizeof(buf), "%s  -  NOW", d.sessioni[k].nome);
        uiSetText(s_tit, buf);
        uiVisibile(s_liveOra, true);
        for (uint8_t i = 0; i < 4; ++i) uiVisibile(s_box[i], false);
        return;
    }
    uiVisibile(s_liveOra, false);
    for (uint8_t i = 0; i < 4; ++i) uiVisibile(s_box[i], true);
    if (k < 0) {
        uiSetText(s_tit, "NEXT UP");
        for (uint8_t i = 0; i < 4; ++i) uiSetText(s_num[i], "--");
        return;
    }
    const F1Sessione &s = d.sessioni[k];
    snprintf(buf, sizeof(buf), "NEXT UP:  %s", strcmp(s.nome, "RACE") == 0 ? "RACE" : s.nome);
    uiSetText(s_tit, buf);
    long resto = (long)(s.inizio - ora);
    if (resto < 0) resto = 0;
    const long val[4] = { resto / 86400, (resto / 3600) % 24, (resto / 60) % 60, resto % 60 };
    for (uint8_t i = 0; i < 4; ++i) {
        snprintf(buf, sizeof(buf), i == 0 ? "%ld" : "%02ld", val[i]);
        uiSetText(s_num[i], buf);
    }
}
