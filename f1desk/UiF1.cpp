/* ============================================================================
 *  UiF1 - LIVE, DRIVERS, CONSTRUCTORS, LAST RACE
 *
 *  All rows are created only once at startup and then filled:
 *  no LVGL object is recreated while running.
 * ========================================================================== */
#include "Ui.h"
#include "BoardLvgl.h"
#include "esp_heap_caps.h"
#include <Preferences.h>

lv_color_t uiColoreGomma(char g)
{
    switch (g) {
        case 'S': return C_F1RED;
        case 'M': return C_GOLD;
        case 'H': return C_TEXT;
        case 'I': return C_GREEN;
        case 'W': return C_BLUE;
        default:  return C_MUTED;
    }
}

/* ===========================================================================
 *  LIVE
 * ========================================================================= */
#define LIVE_RIGHE      12          /* per column: 24 drivers at most */
#define LIVE_RIGA_H     23
#define LIVE_GRIGLIA_Y  66
#define LIVE_COL_STEP   396

struct RigaLive {
    lv_obj_t *sfondo, *pos, *bar, *tla, *nome, *gomma, *freccia, *v1, *v2, *tag;
};

/* background band behind Max's row (created first, so it sits behind the text) */
static lv_obj_t *bandaMax(lv_obj_t *pg, lv_coord_t x, lv_coord_t w, lv_coord_t h)
{
    lv_obj_t *b = uiBox(pg, x, 0, w, h, C_MAX_BG);
    lv_obj_set_style_radius(b, 4, 0);
    uiVisibile(b, false);
    return b;
}

static RigaLive  s_live[LIVE_RIGHE * 2];
static lv_obj_t *s_liveTitolo = nullptr;
static lv_obj_t *s_liveSotto  = nullptr;
static lv_obj_t *s_chipGiro   = nullptr;
static lv_obj_t *s_chipPista  = nullptr;
static lv_obj_t *s_chipStato  = nullptr;
static lv_obj_t *s_lblPista   = nullptr;
static lv_obj_t *s_lblStato   = nullptr;
static lv_obj_t *s_liveVuoto  = nullptr;
static lv_obj_t *s_intest[2][2] = { { nullptr } };
static uint32_t  s_liveVer = 0xFFFFFFFF;
static const F1Live *s_liveSrc = nullptr;     /* live feed or replay: redraw on a switch */

/* local copy so the lock is not held while drawing */
static F1Live *s_L = nullptr;
static F1Dati *s_D = nullptr;

static void creaLive(lv_obj_t *pg)
{
    lv_obj_t *card = uiCard(pg, UI_PAD, UI_PAD, UI_INNER_W, 50);
    lv_obj_set_style_pad_all(card, 6, 0);
    s_liveTitolo = uiCol(card, 2, 0, 500, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    s_liveSotto  = uiCol(card, 2, 22, 500, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);

    s_chipGiro = uiCol(card, 504, 8, 100, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_RIGHT);

    s_chipPista = uiBox(card, 612, 0, 76, 36, C_GREEN);
    s_lblPista = uiLabel(s_chipPista, "GREEN", &lv_font_montserrat_14, C_DARK);
    lv_obj_center(s_lblPista);

    s_chipStato = uiBox(card, 694, 0, 76, 36, C_CARD2);
    s_lblStato = uiLabel(s_chipStato, "--", &lv_font_montserrat_12, C_TEXT);
    lv_obj_center(s_lblStato);

    for (uint8_t col = 0; col < 2; ++col) {
        const lv_coord_t x0 = UI_PAD + col * LIVE_COL_STEP;
        s_intest[col][0] = uiCol(pg, x0 + 192, LIVE_GRIGLIA_Y - 4, 84, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_RIGHT);
        s_intest[col][1] = uiCol(pg, x0 + 278, LIVE_GRIGLIA_Y - 4, 72, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_RIGHT);
        for (uint8_t r = 0; r < LIVE_RIGHE; ++r) {
            RigaLive &R = s_live[col * LIVE_RIGHE + r];
            const lv_coord_t y = LIVE_GRIGLIA_Y + 12 + r * LIVE_RIGA_H;
            R.sfondo  = bandaMax(pg, x0 - 4, LIVE_COL_STEP - 6, LIVE_RIGA_H - 1);
            lv_obj_set_y(R.sfondo, y - 2);
            R.pos     = uiCol(pg, x0,       y, 24, &lv_font_montserrat_16, C_TEXT,  LV_TEXT_ALIGN_RIGHT);
            R.bar     = uiBox(pg, x0 + 28,  y + 1, 4, 17, C_MUTED);
            R.tla     = uiCol(pg, x0 + 36,  y, 42, &lv_font_montserrat_16, C_TEXT,  LV_TEXT_ALIGN_LEFT);
            R.nome    = uiCol(pg, x0 + 80,  y + 3, 58, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
            R.gomma   = uiCol(pg, x0 + 140, y + 1, 32, &lv_font_montserrat_14, C_MUTED, LV_TEXT_ALIGN_LEFT);
            R.freccia = uiCol(pg, x0 + 174, y + 1, 16, &lv_font_montserrat_14, C_GREEN, LV_TEXT_ALIGN_CENTER);
            R.v1      = uiCol(pg, x0 + 192, y + 1, 84, &lv_font_montserrat_14, C_TEXT,  LV_TEXT_ALIGN_RIGHT);
            R.v2      = uiCol(pg, x0 + 278, y + 1, 72, &lv_font_montserrat_14, C_MUTED, LV_TEXT_ALIGN_RIGHT);
            R.tag     = uiCol(pg, x0 + 352, y + 2, 38, &lv_font_montserrat_12, C_YELLOW, LV_TEXT_ALIGN_CENTER);
            uiVisibile(R.bar, false);
        }
    }

    s_liveVuoto = uiCol(pg, UI_PAD + 30, LIVE_GRIGLIA_Y + 20, UI_INNER_W - 60, &lv_font_montserrat_18, C_MUTED, LV_TEXT_ALIGN_CENTER);
    lv_label_set_long_mode(s_liveVuoto, LV_LABEL_LONG_MODE_WRAP);
    uiVisibile(s_liveVuoto, false);
}

static void testoPista(uint8_t s, const char **txt, lv_color_t *bg, lv_color_t *fg)
{
    *fg = C_DARK;
    switch (s) {
        case 2: *txt = "YELLOW"; *bg = C_GOLD;  break;
        case 4: *txt = "SC";     *bg = C_GOLD;  break;
        case 5: *txt = "RED";    *bg = C_F1RED; *fg = C_TEXT; break;
        case 6: *txt = "VSC";    *bg = C_GOLD;  break;
        case 7: *txt = "VSC END"; *bg = C_YELLOW; break;
        case 1: *txt = "GREEN";  *bg = C_GREEN; break;
        default: *txt = "--";    *bg = C_CARD2; *fg = C_MUTED; break;
    }
}

static void testoStato(const F1Live &L, const char **txt, lv_color_t *bg)
{
    const char *st = L.stato;
    if (L.replay) {
        static const char *const V[] = { "REPLAY", "REPLAY 4x", "REPLAY 16x" };
        *txt = L.velocita >= 16 ? V[2] : (L.velocita >= 4 ? V[1] : V[0]);
        *bg = lv_color_hex(0x6E40C9);
        return;
    }
    if (!L.connesso)                            { *txt = "OFFLINE"; *bg = C_CARD2; return; }
    if (strcmp(st, "Started") == 0)             { *txt = "LIVE";    *bg = C_F1RED; return; }
    if (strcmp(st, "Aborted") == 0)             { *txt = "STOPPED"; *bg = C_F1RED; return; }
    if (strcmp(st, "Finished") == 0 ||
        strcmp(st, "Finalised") == 0 ||
        strcmp(st, "Ends") == 0)                { *txt = "FINISHED"; *bg = C_CARD2; return; }
    if (strcmp(st, "Inactive") == 0)            { *txt = "WAITING"; *bg = C_CARD2; return; }
    *txt = "--"; *bg = C_CARD2;
}

/* next session from the Jolpica calendar */
static bool prossimaSessione(const F1Dati &d, char *out, size_t n)
{
    const time_t ora = time(nullptr);
    for (uint8_t i = 0; i < d.nSessioni; ++i) {
        if (d.sessioni[i].inizio + 7200 > ora) {
            char g[16], h[8];
            fmtGiorno(d.sessioni[i].inizio, g, sizeof(g));
            fmtOra(d.sessioni[i].inizio, h, sizeof(h));
            snprintf(out, n, "Next: %s - %s %s %s", d.prossimoNome, d.sessioni[i].nome, g, h);
            return true;
        }
    }
    return false;
}

static void aggiornaLive(bool forza)
{
    if (!dataLock(30)) return;
    const F1Live *src = liveVisibile();
    const bool cambiato = forza || src != s_liveSrc || src->versione != s_liveVer;
    if (cambiato) {
        memcpy(s_L, src, sizeof(F1Live));
        memcpy(s_D, g_f1, sizeof(F1Dati));
        s_liveVer = src->versione;
        s_liveSrc = src;
    }
    dataUnlock();

    /* the overtaking arrows expire by themselves: redraw if there is any */
    bool frecce = false;
    for (uint8_t i = 0; i < s_L->n; ++i) {
        if (s_L->p[i].deltaMs != 0 && millis() - s_L->p[i].deltaMs < F1_DELTA_POS_MS + 2000) frecce = true;
    }
    if (!cambiato && !frecce) return;

    const F1Live &L = *s_L;
    const bool gara = strcmp(L.tipo, "Race") == 0;
    char buf[128];

    /* ---- heading ---- */
    if (L.meeting[0]) snprintf(buf, sizeof(buf), "%s  -  %s", L.meeting, L.sessione);
    else              snprintf(buf, sizeof(buf), "Live timing F1");
    uiSetText(s_liveTitolo, buf);

    const bool attiva = strcmp(L.stato, "Started") == 0 || strcmp(L.stato, "Aborted") == 0;
    if (attiva && L.messaggio[0]) uiSetText(s_liveSotto, L.messaggio);
    else if (prossimaSessione(*s_D, buf, sizeof(buf))) uiSetText(s_liveSotto, buf);
    else uiSetText(s_liveSotto, L.messaggio[0] ? L.messaggio : "");

    if (gara && L.giriTot > 0) snprintf(buf, sizeof(buf), "LAP %u/%u", L.giro, L.giriTot);
    else buf[0] = 0;
    uiSetText(s_chipGiro, buf);

    const char *t;
    lv_color_t bg, fg;
    testoPista(L.pista, &t, &bg, &fg);
    uiSetText(s_lblPista, t);
    uiSetBg(s_chipPista, bg);
    uiSetColor(s_lblPista, fg);
    testoStato(L, &t, &bg);
    uiSetText(s_lblStato, t);
    uiSetBg(s_chipStato, bg);

    for (uint8_t c = 0; c < 2; ++c) {
        uiSetText(s_intest[c][0], L.n == 0 ? "" : (gara ? "GAP" : "BEST LAP"));
        uiSetText(s_intest[c][1], L.n == 0 ? "" : (gara ? "INTERVAL" : "DELTA"));
    }

    /* ---- no data: calendar of the next GP ---- */
    if (L.n == 0 && L.replay) {
        uiSetText(s_liveVuoto, L.messaggio[0] ? L.messaggio : "Loading the replay...");
        uiVisibile(s_liveVuoto, true);
    } else if (L.n == 0) {
        String s = "No data from the live timing.\n\n";
        if (s_D->prossimoNome[0]) {
            s += s_D->prossimoNome;
            s += "  -  ";
            s += s_D->prossimoLuogo;
            s += "\n";
            for (uint8_t i = 0; i < s_D->nSessioni; ++i) {
                char g[16], h[8], r[64];
                fmtGiorno(s_D->sessioni[i].inizio, g, sizeof(g));
                fmtOra(s_D->sessioni[i].inizio, h, sizeof(h));
                snprintf(r, sizeof(r), "\n%s   %s  %s", s_D->sessioni[i].nome, g, h);
                s += r;
            }
        }
        uiSetText(s_liveVuoto, s.c_str());
        uiVisibile(s_liveVuoto, true);
    } else {
        uiVisibile(s_liveVuoto, false);
    }

    /* absolute best time for the gaps in practice/qualifying */
    uint32_t migliore = 0;
    for (uint8_t i = 0; i < L.n; ++i) {
        if (L.p[i].miglioreMs > 0 && (migliore == 0 || L.p[i].miglioreMs < migliore)) migliore = L.p[i].miglioreMs;
    }

    for (uint8_t k = 0; k < LIVE_RIGHE * 2; ++k) {
        RigaLive &R = s_live[k];
        if (k >= L.n) {
            uiSetText(R.pos, ""); uiSetText(R.tla, ""); uiSetText(R.nome, ""); uiSetText(R.gomma, "");
            uiSetText(R.freccia, ""); uiSetText(R.v1, ""); uiSetText(R.v2, ""); uiSetText(R.tag, "");
            uiVisibile(R.bar, false);
            uiVisibile(R.sfondo, false);
            continue;
        }
        const F1LivePilota &p = L.p[k];
        const bool max = uiEMax(p.tla);
        uiVisibile(R.sfondo, max);
        if (p.pos > 0) snprintf(buf, sizeof(buf), "%u", p.pos);
        else           snprintf(buf, sizeof(buf), "-");
        uiSetText(R.pos, buf);
        uiVisibile(R.bar, true);
        uiSetBg(R.bar, lv_color_hex(p.colore));
        uiSetText(R.tla, p.tla);
        uiSetText(R.nome, p.cognome);
        if (p.gomma != 0) {
            snprintf(buf, sizeof(buf), "%c%u", p.gomma, p.giriGomma);
            uiSetText(R.gomma, buf);
            uiSetColor(R.gomma, uiColoreGomma(p.gomma));
        } else {
            uiSetText(R.gomma, "");
        }

        if (p.deltaMs != 0 && millis() - p.deltaMs < F1_DELTA_POS_MS && p.delta != 0) {
            uiSetText(R.freccia, p.delta > 0 ? LV_SYMBOL_UP : LV_SYMBOL_DOWN);
            uiSetColor(R.freccia, p.delta > 0 ? C_GREEN : C_RED);
        } else {
            uiSetText(R.freccia, "");
        }

        if (gara) {
            if (p.pos == 1) snprintf(buf, sizeof(buf), "%u laps", p.giri);
            else            snprintf(buf, sizeof(buf), "%s", p.gap);
            uiSetText(R.v1, buf);
            uiSetText(R.v2, p.pos == 1 ? "" : p.intervallo);
        } else {
            uiSetText(R.v1, p.migliore);
            if (p.miglioreMs > 0 && migliore > 0 && p.miglioreMs > migliore) {
                snprintf(buf, sizeof(buf), "+%.3f", (p.miglioreMs - migliore) / 1000.0f);
            } else {
                buf[0] = 0;
            }
            uiSetText(R.v2, buf);
        }

        if (p.ritirato)   { uiSetText(R.tag, "RET");  uiSetColor(R.tag, C_RED); }
        else if (p.fermo) { uiSetText(R.tag, "STOP"); uiSetColor(R.tag, C_RED); }
        else if (p.inPit) { uiSetText(R.tag, "PIT");  uiSetColor(R.tag, C_YELLOW); }
        else if (gara && p.pit > 0) {
            snprintf(buf, sizeof(buf), "%uS", p.pit);
            uiSetText(R.tag, buf);
            uiSetColor(R.tag, C_MUTED);
        } else {
            uiSetText(R.tag, "");
        }
        uiSetColor(R.pos, p.ritirato ? C_MUTED : C_TEXT);
        uiSetColor(R.tla, p.ritirato ? C_MUTED : (max ? C_MAX : C_TEXT));
        uiSetColor(R.nome, max ? C_MAX : C_MUTED);
    }
}

/* ===========================================================================
 *  DRIVERS
 * ========================================================================= */
#define CLASS_RIGHE   13            /* per column: 26 drivers at most */
#define CLASS_COL_STEP 396
#define CLASS_Y0      30

/* row height: 11 rows per column for a normal grid, 13 if more drivers scored */
static lv_coord_t altezzaRiga(uint8_t perCol) { return perCol > 11 ? 24 : 29; }

struct RigaPilota {
    lv_obj_t *sfondo, *pos, *bar, *cod, *nome, *team, *punti, *vitt;
};
static RigaPilota s_piloti[CLASS_RIGHE * 2];
static lv_obj_t  *s_pilotiTitolo = nullptr;
static uint32_t   s_pilotiVer = 0xFFFFFFFF;

static void creaPiloti(lv_obj_t *pg)
{
    s_pilotiTitolo = uiCol(pg, UI_PAD + 4, 4, UI_INNER_W, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    for (uint8_t col = 0; col < 2; ++col) {
        const lv_coord_t x0 = UI_PAD + col * CLASS_COL_STEP;
        for (uint8_t r = 0; r < CLASS_RIGHE; ++r) {
            RigaPilota &R = s_piloti[col * CLASS_RIGHE + r];
            R.sfondo = bandaMax(pg, x0 - 4, CLASS_COL_STEP - 6, 24);
            R.pos   = uiCol(pg, x0,       0, 28,  &lv_font_montserrat_16, C_TEXT,   LV_TEXT_ALIGN_RIGHT);
            R.bar   = uiBox(pg, x0 + 32,  0, 4, 18, C_MUTED);
            R.cod   = uiCol(pg, x0 + 40,  0, 44,  &lv_font_montserrat_16, C_TEXT,   LV_TEXT_ALIGN_LEFT);
            R.nome  = uiCol(pg, x0 + 86,  0, 104, &lv_font_montserrat_14, C_TEXT,   LV_TEXT_ALIGN_LEFT);
            R.team  = uiCol(pg, x0 + 192, 0, 104, &lv_font_montserrat_12, C_MUTED,  LV_TEXT_ALIGN_LEFT);
            R.punti = uiCol(pg, x0 + 298, 0, 52,  &lv_font_montserrat_16, C_ORANGE, LV_TEXT_ALIGN_RIGHT);
            R.vitt  = uiCol(pg, x0 + 352, 0, 38,  &lv_font_montserrat_12, C_MUTED,  LV_TEXT_ALIGN_RIGHT);
            uiVisibile(R.bar, false);
        }
    }
}

static void fmtPunti(float p, char *out, size_t n)
{
    if (p == (float)(int)p) snprintf(out, n, "%d", (int)p);
    else                    snprintf(out, n, "%.1f", p);
}

static void aggiornaPiloti(bool forza)
{
    if (!dataLock(30)) return;
    if (!forza && g_f1->versione == s_pilotiVer) { dataUnlock(); return; }
    memcpy(s_D, g_f1, sizeof(F1Dati));
    s_pilotiVer = g_f1->versione;
    dataUnlock();

    const F1Dati &d = *s_D;
    char buf[96];
    if (d.nPiloti == 0) snprintf(buf, sizeof(buf), "Drivers' standings: waiting for data...");
    else snprintf(buf, sizeof(buf), "Drivers' standings %s  -  after %u races", d.stagione, d.round);
    uiSetText(s_pilotiTitolo, buf);

    const uint8_t perCol = d.nPiloti > 2 * 11 ? CLASS_RIGHE : 11;
    const lv_coord_t rh = altezzaRiga(perCol);
    for (uint8_t col = 0; col < 2; ++col) {
        for (uint8_t r = 0; r < CLASS_RIGHE; ++r) {
            RigaPilota &R = s_piloti[col * CLASS_RIGHE + r];
            const lv_coord_t y = CLASS_Y0 + r * rh;
            lv_obj_set_y(R.sfondo, y - 3);
            lv_obj_set_height(R.sfondo, rh - 1);
            lv_obj_set_y(R.pos, y);   lv_obj_set_y(R.bar, y + 1); lv_obj_set_y(R.cod, y);
            lv_obj_set_y(R.nome, y + 2); lv_obj_set_y(R.team, y + 3);
            lv_obj_set_y(R.punti, y); lv_obj_set_y(R.vitt, y + 3);
            const uint8_t k = col * perCol + r;
            if (r >= perCol || k >= d.nPiloti) {
                uiSetText(R.pos, ""); uiSetText(R.cod, ""); uiSetText(R.nome, "");
                uiSetText(R.team, ""); uiSetText(R.punti, ""); uiSetText(R.vitt, "");
                uiVisibile(R.bar, false);
                uiVisibile(R.sfondo, false);
                continue;
            }
            const F1PilotaClass &p = d.piloti[k];
            const bool max = uiEMax(p.codice);
            uiVisibile(R.sfondo, max);
            uiSetColor(R.cod, max ? C_MAX : C_TEXT);
            uiSetColor(R.nome, max ? C_MAX : C_TEXT);
            snprintf(buf, sizeof(buf), "%u", p.pos);
            uiSetText(R.pos, buf);
            uiVisibile(R.bar, true);
            uiSetBg(R.bar, lv_color_hex(p.colore));
            uiSetText(R.cod, p.codice);
            uiSetText(R.nome, p.cognome);
            uiSetText(R.team, p.team);
            fmtPunti(p.punti, buf, sizeof(buf));
            uiSetText(R.punti, buf);
            if (p.vittorie > 0) snprintf(buf, sizeof(buf), "%uW", p.vittorie);
            else buf[0] = 0;
            uiSetText(R.vitt, buf);
        }
    }
}

/* ===========================================================================
 *  CONSTRUCTORS
 * ========================================================================= */
struct RigaTeam {
    lv_obj_t *sfondo, *pos, *bar, *nome, *barra, *punti, *vitt;
};
static RigaTeam  s_team[12];
static lv_obj_t *s_teamTitolo = nullptr;
static uint32_t  s_teamVer = 0xFFFFFFFF;

static void creaTeam(lv_obj_t *pg)
{
    s_teamTitolo = uiCol(pg, UI_PAD + 4, 4, UI_INNER_W, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    for (uint8_t r = 0; r < 12; ++r) {
        RigaTeam &R = s_team[r];
        const lv_coord_t y = 32 + r * 26;
        const lv_coord_t x0 = UI_PAD;
        R.sfondo = bandaMax(pg, x0 - 4, UI_INNER_W + 4, 25);
        lv_obj_set_y(R.sfondo, y - 3);
        R.pos  = uiCol(pg, x0, y, 28, &lv_font_montserrat_16, C_TEXT, LV_TEXT_ALIGN_RIGHT);
        R.bar  = uiBox(pg, x0 + 34, y + 1, 5, 18, C_MUTED);
        R.nome = uiCol(pg, x0 + 46, y, 196, &lv_font_montserrat_16, C_TEXT, LV_TEXT_ALIGN_LEFT);
        R.barra = lv_bar_create(pg);
        lv_obj_set_pos(R.barra, x0 + 246, y + 4);
        lv_obj_set_size(R.barra, 356, 12);
        lv_bar_set_range(R.barra, 0, 1000);
        lv_obj_set_style_bg_color(R.barra, C_CARD2, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(R.barra, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_radius(R.barra, 4, LV_PART_MAIN);
        lv_obj_set_style_radius(R.barra, 4, LV_PART_INDICATOR);
        R.punti = uiCol(pg, x0 + 608, y - 1, 84, &lv_font_montserrat_18, C_ORANGE, LV_TEXT_ALIGN_RIGHT);
        R.vitt  = uiCol(pg, x0 + 698, y + 3, 84, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_RIGHT);
        uiVisibile(R.bar, false);
        uiVisibile(R.barra, false);
    }
}

static void aggiornaTeam(bool forza)
{
    if (!dataLock(30)) return;
    if (!forza && g_f1->versione == s_teamVer) { dataUnlock(); return; }
    memcpy(s_D, g_f1, sizeof(F1Dati));
    s_teamVer = g_f1->versione;
    dataUnlock();

    const F1Dati &d = *s_D;
    char buf[96];
    if (d.nTeam == 0) snprintf(buf, sizeof(buf), "Constructors' standings: waiting for data...");
    else snprintf(buf, sizeof(buf), "Constructors' standings %s  -  after %u races", d.stagione, d.round);
    uiSetText(s_teamTitolo, buf);

    const float max = d.nTeam > 0 && d.team[0].punti > 0 ? d.team[0].punti : 1.0f;
    for (uint8_t r = 0; r < 12; ++r) {
        RigaTeam &R = s_team[r];
        if (r >= d.nTeam) {
            uiSetText(R.pos, ""); uiSetText(R.nome, ""); uiSetText(R.punti, ""); uiSetText(R.vitt, "");
            uiVisibile(R.bar, false);
            uiVisibile(R.barra, false);
            uiVisibile(R.sfondo, false);
            continue;
        }
        const F1TeamClass &t = d.team[r];
        /* Max's team: the team of his row in the drivers' standings */
        bool squadraMax = false;
        for (uint8_t i = 0; i < d.nPiloti; ++i) {
            if (uiEMax(d.piloti[i].codice) && strcmp(d.piloti[i].team, t.nome) == 0) squadraMax = true;
        }
        uiVisibile(R.sfondo, squadraMax);
        uiSetColor(R.nome, squadraMax ? C_MAX : C_TEXT);
        snprintf(buf, sizeof(buf), "%u", t.pos);
        uiSetText(R.pos, buf);
        uiVisibile(R.bar, true);
        uiSetBg(R.bar, lv_color_hex(t.colore));
        uiSetText(R.nome, t.nome);
        uiVisibile(R.barra, true);
        lv_obj_set_style_bg_color(R.barra, lv_color_hex(t.colore), LV_PART_INDICATOR);
        lv_bar_set_value(R.barra, (int32_t)(t.punti * 1000.0f / max), LV_ANIM_OFF);
        fmtPunti(t.punti, buf, sizeof(buf));
        uiSetText(R.punti, buf);
        if (t.vittorie > 0) snprintf(buf, sizeof(buf), "%u wins", t.vittorie);
        else buf[0] = 0;
        uiSetText(R.vitt, buf);
    }
}

/* ===========================================================================
 *  LAST RACE
 * ========================================================================= */
struct RigaRis {
    lv_obj_t *sfondo, *pos, *bar, *cod, *nome, *tempo, *griglia, *punti, *gv;
};
static RigaRis   s_ris[CLASS_RIGHE * 2];
static lv_obj_t *s_risTitolo = nullptr;
static uint32_t  s_risVer = 0xFFFFFFFF;

static void creaRis(lv_obj_t *pg)
{
    s_risTitolo = uiCol(pg, UI_PAD + 4, 4, UI_INNER_W, &lv_font_montserrat_18, C_TEXT, LV_TEXT_ALIGN_LEFT);
    for (uint8_t col = 0; col < 2; ++col) {
        const lv_coord_t x0 = UI_PAD + col * CLASS_COL_STEP;
        for (uint8_t r = 0; r < CLASS_RIGHE; ++r) {
            RigaRis &R = s_ris[col * CLASS_RIGHE + r];
            R.sfondo  = bandaMax(pg, x0 - 4, CLASS_COL_STEP - 6, 24);
            R.pos     = uiCol(pg, x0,       0, 26, &lv_font_montserrat_16, C_TEXT,   LV_TEXT_ALIGN_RIGHT);
            R.bar     = uiBox(pg, x0 + 30,  0, 4, 18, C_MUTED);
            R.cod     = uiCol(pg, x0 + 38,  0, 44, &lv_font_montserrat_16, C_TEXT,   LV_TEXT_ALIGN_LEFT);
            R.nome    = uiCol(pg, x0 + 84,  0, 88, &lv_font_montserrat_12, C_MUTED,  LV_TEXT_ALIGN_LEFT);
            R.tempo   = uiCol(pg, x0 + 174, 0, 96, &lv_font_montserrat_14, C_TEXT,   LV_TEXT_ALIGN_RIGHT);
            R.griglia = uiCol(pg, x0 + 272, 0, 48, &lv_font_montserrat_12, C_MUTED,  LV_TEXT_ALIGN_RIGHT);
            R.punti   = uiCol(pg, x0 + 322, 0, 34, &lv_font_montserrat_14, C_ORANGE, LV_TEXT_ALIGN_RIGHT);
            R.gv      = uiCol(pg, x0 + 358, 0, 30, &lv_font_montserrat_12, C_PURPLE, LV_TEXT_ALIGN_CENTER);
            uiVisibile(R.bar, false);
        }
    }
}

static void aggiornaRis(bool forza)
{
    if (!dataLock(30)) return;
    if (!forza && g_f1->versione == s_risVer) { dataUnlock(); return; }
    memcpy(s_D, g_f1, sizeof(F1Dati));
    s_risVer = g_f1->versione;
    dataUnlock();

    const F1Dati &d = *s_D;
    char buf[96];
    if (d.nRis == 0) {
        snprintf(buf, sizeof(buf), "Last race: waiting for data...");
    } else {
        char data[16] = "";
        if (strlen(d.garaData) >= 10) snprintf(data, sizeof(data), "%.2s/%.2s/%.4s", d.garaData + 8, d.garaData + 5, d.garaData);
        snprintf(buf, sizeof(buf), "%s  -  %s", d.garaNome, data);
    }
    uiSetText(s_risTitolo, buf);

    const uint8_t perCol = d.nRis > 2 * 11 ? CLASS_RIGHE : 11;
    const lv_coord_t rh = altezzaRiga(perCol);
    for (uint8_t col = 0; col < 2; ++col) {
        for (uint8_t r = 0; r < CLASS_RIGHE; ++r) {
            RigaRis &R = s_ris[col * CLASS_RIGHE + r];
            const lv_coord_t y = CLASS_Y0 + r * rh;
            lv_obj_set_y(R.sfondo, y - 3);
            lv_obj_set_height(R.sfondo, rh - 1);
            lv_obj_set_y(R.pos, y);       lv_obj_set_y(R.bar, y + 1);   lv_obj_set_y(R.cod, y);
            lv_obj_set_y(R.nome, y + 3);  lv_obj_set_y(R.tempo, y + 1); lv_obj_set_y(R.griglia, y + 3);
            lv_obj_set_y(R.punti, y + 1); lv_obj_set_y(R.gv, y + 3);
            const uint8_t k = col * perCol + r;
            if (r >= perCol || k >= d.nRis) {
                uiSetText(R.pos, ""); uiSetText(R.cod, ""); uiSetText(R.nome, ""); uiSetText(R.tempo, "");
                uiSetText(R.griglia, ""); uiSetText(R.punti, ""); uiSetText(R.gv, "");
                uiVisibile(R.bar, false);
                uiVisibile(R.sfondo, false);
                continue;
            }
            const F1Risultato &x = d.ris[k];
            const bool max = uiEMax(x.codice);
            uiVisibile(R.sfondo, max);
            uiSetColor(R.cod, max ? C_MAX : C_TEXT);
            uiSetColor(R.nome, max ? C_MAX : C_MUTED);
            snprintf(buf, sizeof(buf), "%u", x.pos);
            uiSetText(R.pos, buf);
            uiVisibile(R.bar, true);
            uiSetBg(R.bar, lv_color_hex(x.colore));
            uiSetText(R.cod, x.codice);
            uiSetText(R.nome, x.cognome);
            uiSetText(R.tempo, x.tempo);
            uiSetColor(R.tempo, (x.tempo[0] == 'R' || x.tempo[0] == 'D') ? C_RED : C_TEXT);
            if (x.griglia > 0) snprintf(buf, sizeof(buf), "from %u", x.griglia);
            else               snprintf(buf, sizeof(buf), "pit");
            uiSetText(R.griglia, buf);
            if (x.punti > 0) { char p[12]; fmtPunti(x.punti, p, sizeof(p)); snprintf(buf, sizeof(buf), "+%s", p); }
            else buf[0] = 0;
            uiSetText(R.punti, buf);
            uiSetText(R.gv, x.giroVeloce ? "FL" : "");
        }
    }
}

/* ===========================================================================
 *  MAP: circuit outline and estimated position of the cars
 *
 *  The GPS coordinates of the cars (Position.z) are given by the live timing only to
 *  F1 TV subscribers. Here the position is an ESTIMATE: from the last crossing of the
 *  line (NumberOfLaps) and the last lap time the fraction of the lap
 *  covered is derived, and mapped onto the MultiViewer outline using its
 *  point-by-point reference times. Cars without a known crossing yet
 *  are placed from their gap to the leader. Pit, retired and stopped: hidden.
 * ========================================================================= */
#define MAPPA_X   UI_PAD
#define MAPPA_Y   UI_PAD
#define MAPPA_W   540
#define MAPPA_H   UI_INNER_H
#define MAPPA_MARGINE 22
#define ELENCO_X  (UI_PAD + MAPPA_W + 8)
#define ELENCO_W  (UI_INNER_W - MAPPA_W - 8)
#define ELENCO_RIGHE 22

struct PuntoAuto {
    char tla[4]; char num[4]; uint32_t colore; uint8_t pos; char gomma; uint8_t giriGomma; char gap[14];
    uint32_t passaggioMs, giroMs; char gapLeader[14]; bool nascosta;
};

static lv_obj_t *s_mappaPagina = nullptr;
static lv_obj_t *s_mappa       = nullptr;
static lv_obj_t *s_linea       = nullptr;
static lv_obj_t *s_traguardo   = nullptr;
static lv_obj_t *s_mappaInfo   = nullptr;
static lv_obj_t *s_dot[24]     = { nullptr };
static lv_obj_t *s_dotLbl[24]  = { nullptr };
static lv_obj_t *s_elTit       = nullptr;
struct RigaElenco { lv_obj_t *pos, *bar, *tla, *gomma, *gap, *tocco; };
static RigaElenco s_el[ELENCO_RIGHE];

static lv_point_precise_t *s_pts = nullptr;   /* TRK_MAX + 1 points, PSRAM: lv_line keeps this pointer */
static int16_t   *s_tx = nullptr, *s_ty = nullptr;    /* copy of the outline */
static uint16_t  *s_tt = nullptr;
static uint16_t   s_tn = 0, s_tGiro = 1;
static bool       s_tCompleta = false, s_tTempi = false;
static uint32_t   s_trkVer = 0xFFFFFFFF;
static uint32_t   s_mapLiveVer = 0xFFFFFFFF;
static const F1Live *s_mapSrc = nullptr;
static PuntoAuto  s_auto[24];
static uint8_t    s_nAuto = 0;
static bool       s_sessioneAttiva = false, s_gara = false;
static char       s_sessione[80] = "";
static int32_t    s_minX = 0, s_maxX = 0, s_minY = 0, s_maxY = 0;

/* drivers hidden on the map: one bit per race number (0..127), in NVS.
 * Chosen by tapping the driver's row in the list on the right.             */
static uint8_t s_nascosti[16];

static bool pilotaNascosto(const char *num)
{
    const int n = atoi(num);
    return n > 0 && n < 128 && (s_nascosti[n >> 3] & (1u << (n & 7))) != 0;
}

static void salvaNascosti()
{
    Preferences p;
    if (p.begin("f1desk", false)) { p.putBytes("f1nascosti", s_nascosti, sizeof(s_nascosti)); p.end(); }
}

static void caricaNascosti()
{
    memset(s_nascosti, 0, sizeof(s_nascosti));
    Preferences p;
    if (p.begin("f1desk", true)) {
        if (p.isKey("f1nascosti")) p.getBytes("f1nascosti", s_nascosti, sizeof(s_nascosti));
        p.end();
    }
}

static void aggiornaMappa(bool forza);

static void rigaPilotaCb(lv_event_t *e)
{
    const uint32_t r = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (r >= s_nAuto) return;
    const int n = atoi(s_auto[r].num);
    if (n <= 0 || n >= 128) return;
    s_nascosti[n >> 3] ^= (uint8_t)(1u << (n & 7));
    salvaNascosti();
    aggiornaMappa(true);
}

static void tuttiCb(lv_event_t *e)
{
    const bool nessuno = (uintptr_t)lv_event_get_user_data(e) != 0;
    if (nessuno) {
        for (uint8_t i = 0; i < s_nAuto; ++i) {
            const int n = atoi(s_auto[i].num);
            if (n > 0 && n < 128) s_nascosti[n >> 3] |= (uint8_t)(1u << (n & 7));
        }
    } else {
        memset(s_nascosti, 0, sizeof(s_nascosti));
    }
    salvaNascosti();
    aggiornaMappa(true);
}

static lv_obj_t *bottoncino(lv_obj_t *parent, lv_coord_t x, lv_coord_t w, const char *txt, bool nessuno)
{
    lv_obj_t *b = uiBox(parent, x, 0, w, 22, C_CARD2);
    lv_obj_set_style_radius(b, 4, 0);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(b, 6);
    lv_obj_t *l = uiLabel(b, txt, &lv_font_montserrat_12, C_TEXT);
    lv_obj_center(l);
    lv_obj_add_event_cb(b, tuttiCb, LV_EVENT_CLICKED, (void *)(uintptr_t)(nessuno ? 1 : 0));
    return b;
}

/* circuit coordinates -> pixels in the map (Y upwards in the data) */
static void proietta(int32_t x, int32_t y, int32_t *px, int32_t *py)
{
    const float w = (float)(s_maxX - s_minX), h = (float)(s_maxY - s_minY);
    const float areaW = MAPPA_W - 2 * MAPPA_MARGINE, areaH = MAPPA_H - 2 * MAPPA_MARGINE;
    float k = 1.0f;
    if (w > 0 && h > 0) k = fminf(areaW / w, areaH / h);
    const float offX = MAPPA_MARGINE + (areaW - w * k) / 2.0f;
    const float offY = MAPPA_MARGINE + (areaH - h * k) / 2.0f;
    *px = (int32_t)(offX + (x - s_minX) * k);
    *py = (int32_t)(offY + (s_maxY - y) * k);
}

/* lap fraction 0..1 -> point on the outline (interpolated) */
static void puntoSulGiro(float f, int32_t *x, int32_t *y)
{
    const float target = f * (float)s_tGiro;
    uint16_t lo = 0, hi = s_tn - 1;
    while (hi - lo > 1) {
        const uint16_t m = (lo + hi) / 2;
        if ((float)s_tt[m] <= target) lo = m; else hi = m;
    }
    const float t0 = s_tt[lo], t1 = s_tt[hi];
    const float a = t1 > t0 ? fminf(fmaxf((target - t0) / (t1 - t0), 0.0f), 1.0f) : 0.0f;
    *x = (int32_t)(s_tx[lo] + (s_tx[hi] - s_tx[lo]) * a);
    *y = (int32_t)(s_ty[lo] + (s_ty[hi] - s_ty[lo]) * a);
}

/* "+12.345" -> 12345 ms; 0 if it is not a gap in seconds (e.g. "1L") */
static uint32_t distaccoMs(const char *g)
{
    if (g == nullptr || g[0] != '+') return 0;
    if (strchr(g, 'L') != nullptr) return 0;
    return (uint32_t)(atof(g + 1) * 1000.0f);
}

static void creaMappa(lv_obj_t *pg)
{
    s_mappaPagina = pg;
    s_tx = static_cast<int16_t *>(heap_caps_calloc(TRK_MAX, sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_ty = static_cast<int16_t *>(heap_caps_calloc(TRK_MAX, sizeof(int16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_tt = static_cast<uint16_t *>(heap_caps_calloc(TRK_MAX, sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_pts = static_cast<lv_point_precise_t *>(heap_caps_calloc(TRK_MAX + 1, sizeof(lv_point_precise_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));

    s_mappa = uiCard(pg, MAPPA_X, MAPPA_Y, MAPPA_W, MAPPA_H);
    lv_obj_set_style_pad_all(s_mappa, 0, 0);

    s_linea = lv_line_create(s_mappa);
    lv_obj_set_pos(s_linea, 0, 0);
    lv_obj_set_style_line_width(s_linea, 6, 0);
    lv_obj_set_style_line_color(s_linea, lv_color_hex(0x3A4250), 0);
    lv_obj_set_style_line_rounded(s_linea, true, 0);

    /* finish line: white notch on the first point */
    s_traguardo = uiBox(s_mappa, 0, 0, 12, 12, C_TEXT);
    lv_obj_set_style_radius(s_traguardo, 2, 0);
    uiVisibile(s_traguardo, false);

    for (uint8_t i = 0; i < 24; ++i) {
        lv_obj_t *d = uiBox(s_mappa, 0, 0, 12, 12, C_MUTED);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_color(d, C_BG, 0);
        lv_obj_set_style_border_width(d, 2, 0);
        uiVisibile(d, false);
        s_dot[i] = d;
        lv_obj_t *l = uiLabel(s_mappa, "", &lv_font_montserrat_12, C_TEXT);
        uiVisibile(l, false);
        s_dotLbl[i] = l;
    }

    s_mappaInfo = uiCol(s_mappa, 12, 8, MAPPA_W - 24, &lv_font_montserrat_14, C_MUTED, LV_TEXT_ALIGN_LEFT);

    caricaNascosti();
    lv_obj_t *el = uiCard(pg, ELENCO_X, MAPPA_Y, ELENCO_W, MAPPA_H);
    s_elTit = uiCol(el, 0, 3, 100, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
    bottoncino(el, ELENCO_W - 16 - 104, 46, "ALL", false);
    bottoncino(el, ELENCO_W - 16 - 54, 54, "NONE", true);
    for (uint8_t r = 0; r < ELENCO_RIGHE; ++r) {
        RigaElenco &R = s_el[r];
        const lv_coord_t y = 24 + r * 14;
        R.pos   = uiCol(el, 0,   y, 22, &lv_font_montserrat_12, C_TEXT,  LV_TEXT_ALIGN_RIGHT);
        R.bar   = uiBox(el, 26,  y + 2, 4, 11, C_MUTED);
        R.tla   = uiCol(el, 34,  y, 40, &lv_font_montserrat_12, C_TEXT,  LV_TEXT_ALIGN_LEFT);
        R.gomma = uiCol(el, 76,  y, 20, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_LEFT);
        R.gap   = uiCol(el, 98,  y, ELENCO_W - 16 - 98, &lv_font_montserrat_12, C_MUTED, LV_TEXT_ALIGN_RIGHT);
        uiVisibile(R.bar, false);
        /* transparent area over the row: tap = show/hide on the map */
        R.tocco = lv_obj_create(el);
        lv_obj_remove_style_all(R.tocco);
        lv_obj_set_pos(R.tocco, 0, y - 1);
        lv_obj_set_size(R.tocco, ELENCO_W - 16, 14);
        lv_obj_add_flag(R.tocco, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(R.tocco, rigaPilotaCb, LV_EVENT_CLICKED, (void *)(uintptr_t)r);
    }
}

static void aggiornaMappa(bool forza)
{
    if (s_tx == nullptr || s_ty == nullptr || s_tt == nullptr || s_pts == nullptr) return;
    bool nuovaSagoma = false, nuoviDati = false;
    if (!dataLock(30)) return;
    if (forza || g_trk->versione != s_trkVer) {
        s_tn = g_trk->completo ? g_trk->n : 0;
        s_tCompleta = g_trk->completo && s_tn > 2;
        s_tTempi = g_trk->tempiVeri;
        s_tGiro = g_trk->tGiro ? g_trk->tGiro : 1;
        memcpy(s_tx, g_trk->x, s_tn * sizeof(int16_t));
        memcpy(s_ty, g_trk->y, s_tn * sizeof(int16_t));
        memcpy(s_tt, g_trk->t, s_tn * sizeof(uint16_t));
        s_trkVer = g_trk->versione;
        nuovaSagoma = true;
    }
    const F1Live *src = liveVisibile();
    if (forza || nuovaSagoma || src != s_mapSrc || src->versione != s_mapLiveVer) {
        const F1Live &L = *src;
        s_mapSrc = src;
        s_gara = strcmp(L.tipo, "Race") == 0;
        s_sessioneAttiva = L.connesso && strcmp(L.stato, "Started") == 0;
        s_nAuto = L.n;
        for (uint8_t i = 0; i < L.n; ++i) {
            PuntoAuto &a = s_auto[i];
            const F1LivePilota &p = L.p[i];
            memcpy(a.tla, p.tla, sizeof(a.tla));
            memcpy(a.num, p.num, sizeof(a.num));
            a.colore = p.colore;
            a.giriGomma = p.giriGomma;
            a.pos = p.pos;
            a.gomma = p.gomma;
            a.passaggioMs = p.passaggioMs;
            a.giroMs = p.giroMs;
            a.nascosta = p.inPit || p.ritirato || p.fermo || pilotaNascosto(p.num);
            snprintf(a.gapLeader, sizeof(a.gapLeader), "%s", p.gap);
            if (s_gara) snprintf(a.gap, sizeof(a.gap), "%s", p.pos == 1 ? "LEADER" : p.intervallo);
            else        snprintf(a.gap, sizeof(a.gap), "%s", p.migliore);
        }
        if (L.meeting[0]) snprintf(s_sessione, sizeof(s_sessione), "%s%s - %s", L.replay ? "REPLAY  " : "",
                                   L.meeting, L.sessione);
        else s_sessione[0] = 0;
        s_mapLiveVer = L.versione;
        nuoviDati = true;
    }
    dataUnlock();

    /* outline: limits and line, only when it changes */
    if (nuovaSagoma) {
        if (s_tCompleta) {
            s_minX = s_maxX = s_tx[0]; s_minY = s_maxY = s_ty[0];
            for (uint16_t i = 1; i < s_tn; ++i) {
                if (s_tx[i] < s_minX) s_minX = s_tx[i];
                if (s_tx[i] > s_maxX) s_maxX = s_tx[i];
                if (s_ty[i] < s_minY) s_minY = s_ty[i];
                if (s_ty[i] > s_maxY) s_maxY = s_ty[i];
            }
            uint16_t n = 0;
            for (uint16_t i = 0; i < s_tn; ++i) {
                int32_t px, py;
                proietta(s_tx[i], s_ty[i], &px, &py);
                s_pts[n].x = px; s_pts[n].y = py; n++;
            }
            s_pts[n++] = s_pts[0];                         /* closes the lap */
            lv_line_set_points(s_linea, s_pts, n);
            uiVisibile(s_linea, true);
            lv_obj_set_pos(s_traguardo, (int32_t)s_pts[0].x - 6, (int32_t)s_pts[0].y - 6);
            uiVisibile(s_traguardo, true);
        } else {
            uiVisibile(s_linea, false);
            uiVisibile(s_traguardo, false);
        }
    }

    /* estimated positions: recomputed at every timer tick (they move with time) */
    const uint32_t ora = millis();
    const uint32_t rifMs = s_tTempi ? (uint32_t)s_tGiro * 10 : 0;
    /* time elapsed since the leader's crossing: base for cars without a known crossing */
    int64_t eLeader = -1;
    uint32_t giroLeader = 0;
    if (s_nAuto > 0 && s_auto[0].passaggioMs != 0) {
        eLeader = (int64_t)(ora - s_auto[0].passaggioMs);
        giroLeader = s_auto[0].giroMs;
    }
    uint8_t visibili = 0;
    for (uint8_t i = 0; i < 24; ++i) {
        bool mostra = false;
        int32_t px = 0, py = 0;
        if (i < s_nAuto && s_tCompleta && s_sessioneAttiva && !s_auto[i].nascosta) {
            const PuntoAuto &a = s_auto[i];
            /* expected lap duration: the car's last lap, if plausible */
            uint32_t giro = a.giroMs ? a.giroMs : (giroLeader ? giroLeader : rifMs);
            if (rifMs > 0 && (giro < rifMs * 8 / 10 || giro > rifMs * 2)) giro = rifMs;
            int64_t e = -1;
            if (a.passaggioMs != 0) {
                e = (int64_t)(ora - a.passaggioMs);
            } else if (s_gara && eLeader >= 0) {
                const uint32_t d = i == 0 ? 0 : distaccoMs(a.gapLeader);
                if (i == 0 || d > 0) { e = eLeader - (int64_t)d; while (e < 0 && giro > 0) e += giro; }
            }
            if (giro > 0 && e >= 0 && e < (int64_t)giro * 25 / 10) {
                float f = (float)e / (float)giro;
                if (f > 0.995f) f = 0.995f;                 /* wait for the crossing of the line */
                int32_t x, y;
                puntoSulGiro(f, &x, &y);
                proietta(x, y, &px, &py);
                mostra = true;
            }
        }
        if (!mostra) {
            uiVisibile(s_dot[i], false);
            uiVisibile(s_dotLbl[i], false);
            continue;
        }
        visibili++;
        /* Max: bigger dot with a gold ring and a gold label */
        const bool max = uiEMax(s_auto[i].tla);
        const lv_coord_t r = max ? 9 : 6;
        if (lv_obj_get_width(s_dot[i]) != 2 * r) {
            lv_obj_set_size(s_dot[i], 2 * r, 2 * r);
            lv_obj_set_style_border_color(s_dot[i], max ? C_MAX : C_BG, 0);
            uiSetColor(s_dotLbl[i], max ? C_MAX : C_TEXT);
        }
        lv_obj_set_pos(s_dot[i], px - r, py - r);
        uiSetBg(s_dot[i], lv_color_hex(s_auto[i].colore));
        uiVisibile(s_dot[i], true);
        uiSetText(s_dotLbl[i], s_auto[i].tla);
        lv_obj_set_pos(s_dotLbl[i], px + 7, py - 16);
        uiVisibile(s_dotLbl[i], true);
    }
    /* Max on top: moving an object redraws its whole parent (the map),
     * so only do it when his dot is not already the topmost one */
    for (uint8_t i = 0; i < s_nAuto && i < 24; ++i) {
        if (!uiEMax(s_auto[i].tla) || lv_obj_has_flag(s_dot[i], LV_OBJ_FLAG_HIDDEN)) continue;
        lv_obj_t *par = lv_obj_get_parent(s_dot[i]);
        const int32_t ultimo = (int32_t)lv_obj_get_child_count(par) - 1;
        if (lv_obj_get_index(s_dotLbl[i]) != ultimo) {
            lv_obj_move_foreground(s_dot[i]);
            lv_obj_move_foreground(s_dotLbl[i]);
        }
    }

    char buf[128];
    if (!s_tCompleta)             snprintf(buf, sizeof(buf), "%s", "Circuit outline on its way (MultiViewer)...");
    else if (!s_sessioneAttiva)   snprintf(buf, sizeof(buf), "%s%sNo session in progress", s_sessione, s_sessione[0] ? "   -   " : "");
    else if (visibili == 0)       snprintf(buf, sizeof(buf), "%s   -   positions from the next crossing of the line", s_sessione);
    else                          snprintf(buf, sizeof(buf), "%s   -   estimated positions", s_sessione);
    uiSetText(s_mappaInfo, buf);

    if (!nuoviDati && !forza) return;
    uiSetText(s_elTit, "TAP: SHOW/HIDE");
    for (uint8_t r = 0; r < ELENCO_RIGHE; ++r) {
        RigaElenco &R = s_el[r];
        if (r >= s_nAuto) {
            uiSetText(R.pos, ""); uiSetText(R.tla, ""); uiSetText(R.gomma, ""); uiSetText(R.gap, "");
            uiVisibile(R.bar, false);
            continue;
        }
        const PuntoAuto &a = s_auto[r];
        snprintf(buf, sizeof(buf), "%u", a.pos);
        uiSetText(R.pos, a.pos ? buf : "-");
        uiVisibile(R.bar, true);
        uiSetBg(R.bar, lv_color_hex(a.colore));
        uiSetText(R.tla, a.tla);
        uiSetColor(R.tla, uiEMax(a.tla) ? C_MAX : C_TEXT);
        if (a.gomma) { snprintf(buf, sizeof(buf), "%c", a.gomma); uiSetText(R.gomma, buf); uiSetColor(R.gomma, uiColoreGomma(a.gomma)); }
        else uiSetText(R.gomma, "");
        uiSetText(R.gap, a.gap);
        /* driver excluded from the map: dimmed row */
        const lv_opa_t opa = pilotaNascosto(a.num) ? LV_OPA_30 : LV_OPA_COVER;
        lv_obj_set_style_opa(R.pos, opa, 0);
        lv_obj_set_style_opa(R.bar, opa, 0);
        lv_obj_set_style_opa(R.tla, opa, 0);
        lv_obj_set_style_opa(R.gomma, opa, 0);
        lv_obj_set_style_opa(R.gap, opa, 0);
    }
}

/* the cars move continuously: redraw every 300 ms with the page visible */
static void timerMappa(lv_timer_t *t)
{
    (void)t;
    if (s_mappaPagina != nullptr && !lv_obj_has_flag(s_mappaPagina, LV_OBJ_FLAG_HIDDEN) && boardIsScreenOn()) {
        aggiornaMappa(false);
    }
}

/* ===========================================================================
 *  API
 * ========================================================================= */
void uiF1Create(lv_obj_t *pagine[UI_F1_PAGINE])
{
    s_L = static_cast<F1Live *>(heap_caps_calloc(1, sizeof(F1Live), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_D = static_cast<F1Dati *>(heap_caps_calloc(1, sizeof(F1Dati), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    creaLive(pagine[PAG_LIVE]);
    creaMappa(pagine[PAG_MAP]);
    lv_timer_create(timerMappa, 300, nullptr);
    creaPiloti(pagine[PAG_DRIVERS]);
    creaTeam(pagine[PAG_TEAMS]);
    creaRis(pagine[PAG_RESULT]);
}

void uiF1Update(uint8_t pagina, bool forza)
{
    if (s_L == nullptr || s_D == nullptr) return;
    switch (pagina) {
        case PAG_LIVE:    aggiornaLive(forza);   break;
        case PAG_MAP:     aggiornaMappa(forza);  break;
        case PAG_DRIVERS: aggiornaPiloti(forza); break;
        case PAG_TEAMS:   aggiornaTeam(forza);   break;
        case PAG_RESULT:  aggiornaRis(forza);    break;
        default: break;
    }
}

void uiF1Stato(char *out, size_t n)
{
    bool live = false;
    bool connesso = false;
    char sess[80] = "";
    char prossima[128] = "";
    uint8_t giro = 0, tot = 0;
    bool replay = false;
    uint8_t vel = 1;
    if (dataLock(20)) {
        live = g_f1live->connesso && strcmp(g_f1live->stato, "Started") == 0;
        connesso = g_f1live->connesso;
        snprintf(sess, sizeof(sess), "%s - %s", g_f1live->meeting, g_f1live->sessione);
        giro = g_f1live->giro;
        tot = g_f1live->giriTot;
        if (!live && replayInCorso() && g_replay->n > 0) {
            replay = true;
            snprintf(sess, sizeof(sess), "%s", g_replay->meeting);
            giro = g_replay->giro;
            tot = g_replay->giriTot;
            vel = g_replay->velocita;
        }
        prossimaSessione(*g_f1, prossima, sizeof(prossima));
        dataUnlock();
    }
    if (replay) {
        snprintf(out, n, "REPLAY:  %s   lap %u/%u%s   -   %s", sess, giro, tot,
                 vel >= 16 ? "  (16x)" : (vel >= 4 ? "  (4x)" : ""), prossima[0] ? prossima : "");
    } else if (live) {
        if (tot > 0) snprintf(out, n, "LIVE:  %s   lap %u/%u", sess, giro, tot);
        else         snprintf(out, n, "LIVE:  %s", sess);
    } else if (prossima[0]) {
        snprintf(out, n, "%s%s", prossima, connesso ? "   (live timing connected)" : "");
    } else {
        snprintf(out, n, "Formula 1  -  Jolpica data and F1 live timing");
    }
}
