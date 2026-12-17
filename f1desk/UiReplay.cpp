/* ============================================================================
 *  UiReplay - REPLAYS page: pick one of Max's 2026 wins and control playback.
 *  The race itself plays on the LIVE and MAP pages.
 * ========================================================================== */
#include "Ui.h"
#include "Replay.h"

static constexpr uint8_t N_CARTE = 5;
static lv_obj_t *s_carta[N_CARTE] = { nullptr };
static lv_obj_t *s_stato = nullptr, *s_statoGara = nullptr;
static lv_obj_t *s_btnVel[3] = { nullptr };
static StatoReplay s_ultimo = { -2, REPLAY_FERMO, 0, 0, 0, false, "" };

static void cartaCb(lv_event_t *e)
{
    const uint8_t i = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    replayAvvia(i);
    uiVaiA(PAG_LIVE);
}

static void velCb(lv_event_t *e)
{
    replaySetVelocita((uint8_t)(uintptr_t)lv_event_get_user_data(e));
}

static void finaleCb(lv_event_t *e) { (void)e; replayVaiFinale(); uiVaiA(PAG_LIVE); }
static void capoCb(lv_event_t *e)   { (void)e; replayDaCapo(); }
static void fermaCb(lv_event_t *e)  { (void)e; replayFerma(); }
static void guardaCb(lv_event_t *e) { (void)e; uiVaiA(PAG_LIVE); }

static lv_obj_t *bottone(lv_obj_t *pg, lv_coord_t x, lv_coord_t y, lv_coord_t w, const char *txt,
                         lv_event_cb_t cb, uintptr_t dato)
{
    lv_obj_t *b = lv_button_create(pg);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 42);
    lv_obj_set_style_bg_color(b, C_CARD2, 0);
    lv_obj_set_style_border_color(b, C_BORDER, 0);
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)dato);
    lv_obj_t *l = uiLabel(b, txt, &lv_font_montserrat_14, C_TEXT);
    lv_obj_center(l);
    return b;
}

void uiReplayCreate(lv_obj_t *pg)
{
    lv_obj_t *t = uiCol(pg, UI_PAD + 4, 4, UI_INNER_W, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(t, "MAX'S 2026 WINS   " LV_SYMBOL_PLAY "  replayed lap by lap, as if live");

    const lv_coord_t w = (UI_INNER_W - 16) / 3, h = 106;
    for (uint8_t i = 0; i < N_CARTE && i < N_REPLAY; ++i) {
        const GaraReplay &g = REPLAY_GARE[i];
        const lv_coord_t x = UI_PAD + (i % 3) * (w + 8), y = 32 + (i / 3) * (h + 8);
        lv_obj_t *c = uiCard(pg, x, y, w, h);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(c, cartaCb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        lv_obj_set_style_pad_all(c, 8, 0);
        lv_obj_t *n = uiCol(c, 0, 0, w - 18, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
        lv_label_set_text(n, g.nome);
        lv_obj_t *dl = uiCol(c, 0, 24, w - 18, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
        char buf[64];
        snprintf(buf, sizeof(buf), "%s  -  %s", g.data, g.luogo);
        lv_label_set_text(dl, buf);
        lv_obj_t *nota = uiCol(c, 0, 44, w - 18, &lv_font_montserrat_14, C_MAX, LV_TEXT_ALIGN_LEFT);
        lv_label_set_long_mode(nota, LV_LABEL_LONG_MODE_WRAP);
        lv_label_set_text(nota, g.nota);
        /* the labels must not swallow the tap */
        for (uint32_t k = 0; k < lv_obj_get_child_count(c); ++k) lv_obj_remove_flag(lv_obj_get_child(c, k), LV_OBJ_FLAG_CLICKABLE);
        s_carta[i] = c;
    }

    /* sixth slot: what is playing */
    lv_obj_t *st = uiCard(pg, UI_PAD + 2 * (w + 8), 32 + h + 8, w, h);
    lv_obj_set_style_pad_all(st, 8, 0);
    lv_obj_t *sl = uiCol(st, 0, 0, w - 18, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    lv_label_set_text(sl, "NOW PLAYING");
    s_statoGara = uiCol(st, 0, 18, w - 18, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_stato = uiCol(st, 0, 44, w - 18, &lv_font_montserrat_14, C_MUTED, LV_TEXT_ALIGN_LEFT);
    lv_label_set_long_mode(s_stato, LV_LABEL_LONG_MODE_WRAP);

    /* controls */
    const lv_coord_t yb = 32 + 2 * (h + 8) + 6;
    const lv_coord_t bw = (UI_INNER_W - 6 * 8) / 7;
    s_btnVel[0] = bottone(pg, UI_PAD + 0 * (bw + 8), yb, bw, "1x", velCb, 1);
    s_btnVel[1] = bottone(pg, UI_PAD + 1 * (bw + 8), yb, bw, "4x", velCb, 4);
    s_btnVel[2] = bottone(pg, UI_PAD + 2 * (bw + 8), yb, bw, "16x", velCb, 16);
    bottone(pg, UI_PAD + 3 * (bw + 8), yb, bw, "Last 5 laps", finaleCb, 0);
    bottone(pg, UI_PAD + 4 * (bw + 8), yb, bw, LV_SYMBOL_REFRESH " Restart", capoCb, 0);
    bottone(pg, UI_PAD + 5 * (bw + 8), yb, bw, LV_SYMBOL_STOP " Stop", fermaCb, 0);
    lv_obj_t *g = bottone(pg, UI_PAD + 6 * (bw + 8), yb, bw, "Watch " LV_SYMBOL_RIGHT, guardaCb, 0);
    uiSetBg(g, C_F1RED);
}

void uiReplayUpdate(bool forza)
{
    StatoReplay s;
    replayStato(s);
    if (!forza && memcmp(&s, &s_ultimo, sizeof(s)) == 0) return;
    s_ultimo = s;

    for (uint8_t i = 0; i < N_CARTE && i < N_REPLAY; ++i) {
        const bool scelta = (int)i == s.gara;
        lv_obj_set_style_border_color(s_carta[i], scelta ? C_MAX : C_BORDER, 0);
        lv_obj_set_style_border_width(s_carta[i], scelta ? 2 : 1, 0);
    }
    static const uint8_t VEL[3] = { 1, 4, 16 };
    for (uint8_t i = 0; i < 3; ++i) {
        const bool on = s.velocita == VEL[i];
        uiSetBg(s_btnVel[i], on ? C_ORANGE : C_CARD2);
    }

    char buf[96];
    if (s.gara < 0) {
        uiSetText(s_statoGara, "Nothing");
        uiSetText(s_stato, "Tap a race to play it on the LIVE and MAP pages.");
        return;
    }
    uiSetText(s_statoGara, REPLAY_GARE[s.gara].nome);
    switch (s.fase) {
        case REPLAY_CARICA:   snprintf(buf, sizeof(buf), "%s", s.messaggio); break;
        case REPLAY_IN_CORSO: snprintf(buf, sizeof(buf), "Lap %u of %u at %ux", s.giro, s.giriTot, s.velocita); break;
        case REPLAY_FINITO:   snprintf(buf, sizeof(buf), "Finished. Starting again in a minute."); break;
        case REPLAY_ERRORE:   snprintf(buf, sizeof(buf), "%s", s.messaggio); break;
        default:              snprintf(buf, sizeof(buf), "%s", s.sospeso ? "Paused: a live session is on" : s.messaggio); break;
    }
    uiSetText(s_stato, buf);
}
