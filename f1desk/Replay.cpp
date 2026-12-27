/* ============================================================================
 *  Replay - see Replay.h
 *
 *  The download, gzip and element-by-element JSON parsing follow af1-pit-wall's
 *  F1Data.cpp (MIT, AF1 contributors); the playback is written for this
 *  project's F1Live structure so the LIVE and MAP pages work unchanged.
 * ========================================================================== */
#include "Replay.h"

#include <ArduinoJson.h>
#include <miniz.h>            /* the ESP32 ROM decompressor (tinfl) */

#include "AppConfig.h"
#include "Clients.h"
#include "DataModel.h"
#include "Notify.h"
#include "PsramJson.h"
#include "esp_heap_caps.h"

const GaraReplay REPLAY_GARE[] = {
    { 11731, 12,  "Bahrain GP",     "Oct 4, 2026",  "Sepang, Malaysia", "Moved to Sepang. Pole, win, fastest lap" },
    { 11388, 61,  "Singapore GP",   "Oct 11, 2026", "Marina Bay",       "Lights to flag from pole, under the lights" },
    { 11404, 65,  "Mexico City GP", "Nov 1, 2026",  "Mexico City",      "From P5 on the grid to the win" },
    { 11420, 152, "Las Vegas GP",   "Nov 21, 2026", "Las Vegas Strip",  "Pole and win on the Strip" },
    { 11436, 70,  "Abu Dhabi GP",   "Dec 6, 2026",  "Yas Marina",       "Season finale: from P4 to the win" },
};
const uint8_t N_REPLAY = sizeof(REPLAY_GARE) / sizeof(REPLAY_GARE[0]);

#define API "https://api.openf1.org/v1/"
static constexpr uint8_t  MAX_PIL   = 24;
static constexpr uint8_t  MAX_GIRI  = 90;
static constexpr int      MAX_EV    = 8000;
static constexpr int      MAX_RC    = 160;
static constexpr int      MAX_STINT = 160;
static constexpr int64_t  PRIMA_VIA_MS  = 60000;    /* show the grid for a minute */
static constexpr int64_t  DOPO_FINE_MS  = 120000;   /* stay on the result for 2 minutes */
static constexpr uint32_t PAUSA_FINE_MS = 60000;    /* then start again after a minute */

/* ---------- loaded race (PSRAM) ---------- */
struct Pil { char num[4]; char tla[4]; char cognome[20]; char team[24]; uint32_t colore; };
struct Rc  { char msg[80]; uint8_t pista; bool bandiera; };   /* pista: 0 = no change */
struct Stint { uint8_t pil, lapStart, lapEnd, eta; char gomma; };
enum : uint8_t { EV_POS, EV_GIRO, EV_PIT_IN, EV_PIT_OUT, EV_RC, EV_VIA };
struct Ev { int64_t t; int32_t v; uint16_t w; uint8_t tipo, pil; };

struct Gara {
    uint8_t  nPil;
    Pil      pil[MAX_PIL];
    int64_t  inizioGiro[MAX_PIL][MAX_GIRI + 2];   /* date_start of each lap, 0 = unknown */
    uint32_t durata[MAX_PIL][MAX_GIRI + 2];       /* lap_duration ms */
    int      nRc;
    Rc       rc[MAX_RC];
    int      nStint;
    Stint    stint[MAX_STINT];
    int      nEv;
    Ev       ev[MAX_EV];
    int64_t  via, inizio, fine;
    uint8_t  giriTot;
};
static Gara   *G = nullptr;
static F1Live *s_L = nullptr;          /* work copy, pushed to g_replay */

/* ---------- playback state ---------- */
static int64_t  s_t = 0;               /* replay clock, UTC ms */
static int64_t  s_tRif = 0;            /* replay clock at s_msRif */
static uint32_t s_msRif = 0;
static int      s_prossimo = 0;        /* next event to apply */
static int64_t  s_primo[MAX_GIRI + 2]; /* first crossing of each lap (leader) */
static int64_t  s_ultimo[MAX_GIRI + 2];/* last crossing of each lap so far */
static int64_t  s_passaggio[MAX_PIL];  /* last crossing of each driver, replay ms */
static int64_t  s_pitFine[MAX_PIL];
static uint8_t  s_giriLeader = 0;
static bool     s_finito = false;      /* the replay reached the end */
static uint32_t s_fineMs = 0;          /* millis() when it did */

/* ---------- requests and status ---------- */
static volatile int8_t  s_richiesta = -1;     /* race to start */
static volatile bool    s_richiestaFerma = false;
static volatile bool    s_richiestaFinale = false;
static volatile bool    s_richiestaDaCapo = false;
static volatile uint8_t s_velocita = 1;
static volatile bool    s_attivo = false;     /* a replay is loaded or loading */
static StatoReplay      s_stato = { -1, REPLAY_FERMO, 1, 0, 0, false, "" };
static portMUX_TYPE     s_mux = portMUX_INITIALIZER_UNLOCKED;

bool replayInCorso() { return s_attivo; }

void replayAvvia(uint8_t gara)   { if (gara < N_REPLAY) s_richiesta = (int8_t)gara; }
void replayFerma()               { s_richiestaFerma = true; }
void replayVaiFinale()           { s_richiestaFinale = true; }
void replayDaCapo()              { s_richiestaDaCapo = true; }
void replaySetVelocita(uint8_t v)
{
    const uint8_t vel = (v == 4 || v == 16) ? v : 1;
    s_velocita = vel;
    portENTER_CRITICAL(&s_mux);
    s_stato.velocita = vel;   /* so the UI highlight follows even when no replay runs */
    portEXIT_CRITICAL(&s_mux);
}

void replayStato(StatoReplay &out)
{
    portENTER_CRITICAL(&s_mux);
    out = s_stato;
    portEXIT_CRITICAL(&s_mux);
}

static void stato(FaseReplay fase, const char *fmt = nullptr, ...)
{
    char buf[80] = "";
    if (fmt != nullptr) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(buf, sizeof(buf), fmt, ap);
        va_end(ap);
    }
    portENTER_CRITICAL(&s_mux);
    s_stato.fase = fase;
    if (fmt != nullptr) memcpy(s_stato.messaggio, buf, sizeof(buf));
    portEXIT_CRITICAL(&s_mux);
    if (fmt != nullptr) Serial.printf("[REPLAY] %s\n", buf);
}

/* ===========================================================================
 *  Download: gzip into PSRAM, unzip with the ROM, parse one element at a time
 * ========================================================================= */
int64_t isoMs(const char *s)
{
    if (!s || strlen(s) < 19) return 0;
    const int Y = atoi(s), M = atoi(s + 5), D = atoi(s + 8);
    const int h = atoi(s + 11), mi = atoi(s + 14), se = atoi(s + 17);
    int ms = 0;
    if (s[19] == '.')
        for (int i = 0, mul = 100; i < 3 && isdigit((unsigned char)s[20 + i]); i++, mul /= 10) ms += (s[20 + i] - '0') * mul;
    const int y = Y - (M <= 2);
    const int era = y / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * ((M + 9) % 12) + 2) / 5 + D - 1;
    const int64_t days = (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
    return (((days * 24 + h) * 60 + mi) * 60 + se) * 1000 + ms;
}

static void isoDi(int64_t ms, char *out, size_t n)
{
    const time_t s = (time_t)(ms / 1000);
    struct tm t;
    gmtime_r(&s, &t);
    snprintf(out, n, "%04d-%02d-%02dT%02d:%02d:%02d.%03d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
             t.tm_hour, t.tm_min, t.tm_sec, (int)(ms % 1000));
}

static bool gunzip(char *&buf, size_t &len)
{
    const uint8_t *b = reinterpret_cast<const uint8_t *>(buf);
    if (len < 2 || b[0] != 0x1f || b[1] != 0x8b) return true;          /* not compressed */
    if (len < 18 || b[3] != 0) return false;                          /* OpenF1 sends no extra fields */
    const size_t size = b[len - 4] | b[len - 3] << 8 | b[len - 2] << 16 | (size_t)b[len - 1] << 24;
    if (size > 4000000) return false;
    char *out = static_cast<char *>(heap_caps_malloc(size + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    /* the decompressor's state is about 11 KB: in PSRAM, not on the task stack */
    tinfl_decompressor *dec = static_cast<tinfl_decompressor *>(
        heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (out == nullptr || dec == nullptr) { free(out); free(dec); return false; }
    tinfl_init(dec);
    size_t inLen = len - 18, outLen = size;
    const tinfl_status st = tinfl_decompress(dec, b + 10, &inLen, reinterpret_cast<mz_uint8 *>(out),
                                             reinterpret_cast<mz_uint8 *>(out), &outLen,
                                             TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(dec);
    free(buf);
    buf = out;
    len = outLen;
    return st == TINFL_STATUS_DONE && outLen == size;
}

struct MemReader {
    const char *p, *end;
    int read() { return p < end ? (uint8_t)*p++ : -1; }
    size_t readBytes(char *out, size_t n)
    {
        size_t k = 0;
        for (; k < n && p < end; k++) out[k] = *p++;
        return k;
    }
};

typedef void (*ElemCb)(JsonDocument &d);

static void analizza(const char *json, size_t len, JsonDocument &filtro, ElemCb cb)
{
    MemReader r{ json, json + len };
    int c;
    while ((c = r.read()) >= 0 && c != '[') {}
    uint32_t n = 0;
    while (c >= 0) {
        JsonDocument d(PSRAM_JSON);
        if (deserializeJson(d, r, DeserializationOption::Filter(filtro))) break;
        cb(d);
        /* a big feed takes seconds to parse: let the idle task (watchdog) run */
        if (++n % 25 == 0) vTaskDelay(1);
        while ((c = r.read()) >= 0 && c != ',' && c != ']') {}
        if (c != ',') break;
    }
}

/* HTTP code (200 ok), or < 0 on a network error */
static int scarica(const char *url, JsonDocument &filtro, ElemCb cb)
{
    String corpo;
    int code = httpGet(url, corpo, true);
    if (code == 200) {
        size_t len = corpo.length();
        char *buf = static_cast<char *>(heap_caps_malloc(len + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (buf == nullptr) return -13;
        memcpy(buf, corpo.c_str(), len);
        corpo = String();
        if (!gunzip(buf, len)) code = -12;
        else analizza(buf, len, filtro, cb);
        free(buf);
    }
    Serial.printf("[REPLAY] GET %s -> %d\n", url + strlen(API), code);
    return code;
}

/* ===========================================================================
 *  Parsing callbacks
 * ========================================================================= */
static int indicePilota(int num)
{
    char n[4];
    snprintf(n, sizeof(n), "%d", num);
    for (uint8_t i = 0; i < G->nPil; ++i) if (strcmp(G->pil[i].num, n) == 0) return i;
    return -1;
}

static int s_evPersi = 0;              /* events dropped because ev[] was full */

static void aggiungiEv(int64_t t, uint8_t tipo, int pil, int32_t v, uint16_t w)
{
    if (t == 0) return;
    if (G->nEv >= MAX_EV) { s_evPersi++; return; }
    G->ev[G->nEv++] = { t, v, w, tipo, (uint8_t)(pil < 0 ? 255 : pil) };
}

static void suPilota(JsonDocument &d)
{
    if (G->nPil >= MAX_PIL) return;
    const int num = d["driver_number"] | 0;
    if (num <= 0 || num >= 100) return;
    Pil &p = G->pil[G->nPil++];
    memset(&p, 0, sizeof(p));
    snprintf(p.num, sizeof(p.num), "%d", num);
    asciiFold(d["name_acronym"] | "", p.tla, sizeof(p.tla));
    asciiFold(d["last_name"] | "", p.cognome, sizeof(p.cognome));
    asciiFold(d["team_name"] | "", p.team, sizeof(p.team));
    p.colore = (uint32_t)strtoul(d["team_colour"] | "8B949E", nullptr, 16);
}

static void suGiro(JsonDocument &d)
{
    const int i = indicePilota(d["driver_number"] | 0);
    const int g = d["lap_number"] | 0;
    if (i < 0 || g < 1 || g > MAX_GIRI) return;
    G->inizioGiro[i][g] = isoMs(d["date_start"] | "");
    G->durata[i][g] = (uint32_t)((d["lap_duration"] | 0.0f) * 1000.0f);
}

static void suPosizione(JsonDocument &d)
{
    const int i = indicePilota(d["driver_number"] | 0);
    const int pos = d["position"] | 0;
    if (i >= 0 && pos > 0) aggiungiEv(isoMs(d["date"] | ""), EV_POS, i, pos, 0);
}

static void suStint(JsonDocument &d)
{
    const int i = indicePilota(d["driver_number"] | 0);
    if (i < 0 || G->nStint >= MAX_STINT) return;
    const char *c = d["compound"] | "";
    char g = '?';
    if (strcmp(c, "SOFT") == 0) g = 'S';
    else if (strcmp(c, "MEDIUM") == 0) g = 'M';
    else if (strcmp(c, "HARD") == 0) g = 'H';
    else if (strcmp(c, "INTERMEDIATE") == 0) g = 'I';
    else if (strcmp(c, "WET") == 0) g = 'W';
    Stint &s = G->stint[G->nStint++];
    s.pil = (uint8_t)i;
    s.lapStart = (uint8_t)(d["lap_start"] | 1);
    s.lapEnd = (uint8_t)(d["lap_end"] | 255);
    s.eta = (uint8_t)(d["tyre_age_at_start"] | 0);
    s.gomma = g;
}

static void suPit(JsonDocument &d)
{
    const int i = indicePilota(d["driver_number"] | 0);
    if (i < 0) return;
    const int64_t t = isoMs(d["date"] | "");
    float dur = d["pit_duration"] | 0.0f;
    if (dur <= 0.0f || dur > 120.0f) dur = 24.0f;
    aggiungiEv(t, EV_PIT_IN, i, 0, 0);
    aggiungiEv(t + (int64_t)(dur * 1000.0f), EV_PIT_OUT, i, 0, 0);
}

static void suDirezione(JsonDocument &d)
{
    if (G->nRc >= MAX_RC) return;
    const char *cat = d["category"] | "";
    const char *flag = d["flag"] | "";
    const char *scope = d["scope"] | "";
    const char *msg = d["message"] | "";
    uint8_t pista = 0;
    bool bandiera = false;
    if (strcmp(cat, "SafetyCar") == 0) {
        if (strstr(msg, "VSC DEPLOYED") || strstr(msg, "VIRTUAL SAFETY CAR DEPLOYED")) pista = 6;
        else if (strstr(msg, "VSC ENDING") || strstr(msg, "VIRTUAL SAFETY CAR ENDING")) pista = 7;
        else if (strstr(msg, "SAFETY CAR DEPLOYED")) pista = 4;
    } else if (strcmp(cat, "Flag") == 0) {
        if (strcmp(scope, "Track") != 0 && strcmp(flag, "CHEQUERED") != 0) return;   /* sector flags: too many */
        if (strcmp(flag, "RED") == 0) pista = 5;
        else if (strcmp(flag, "GREEN") == 0 || strcmp(flag, "CLEAR") == 0) pista = 1;
        else if (strcmp(flag, "CHEQUERED") == 0) bandiera = true;
    } else if (strcmp(cat, "Other") != 0) {
        return;                                    /* DRS, car events: not shown */
    }
    Rc &r = G->rc[G->nRc];
    const int giro = d["lap_number"] | 0;
    char testo[72];
    asciiFold(msg, testo, sizeof(testo));
    if (giro > 0) snprintf(r.msg, sizeof(r.msg), "L%d  %s", giro, testo);
    else          snprintf(r.msg, sizeof(r.msg), "%s", testo);
    r.pista = pista;
    r.bandiera = bandiera;
    aggiungiEv(isoMs(d["date"] | ""), EV_RC, -1, G->nRc, 0);
    G->nRc++;
}

/* track outline from one lap of car positions */
static Tracciato *s_trk = nullptr;
static int64_t    s_trkInizio = 0;

static void suPosizioneAuto(JsonDocument &d)
{
    if (s_trk->n >= TRK_MAX) return;
    const int64_t t = isoMs(d["date"] | "");
    const int x = d["x"] | 0, y = d["y"] | 0;
    if (x == 0 && y == 0) return;
    /* skip repeated points (car standing still) */
    if (s_trk->n > 0 && s_trk->x[s_trk->n - 1] == x && s_trk->y[s_trk->n - 1] == y) return;
    s_trk->x[s_trk->n] = (int16_t)constrain(x, -32000, 32000);
    s_trk->y[s_trk->n] = (int16_t)constrain(y, -32000, 32000);
    s_trk->t[s_trk->n] = (uint16_t)constrain((t - s_trkInizio) / 10, 0, 65000);
    s_trk->n++;
}

/* ===========================================================================
 *  Loading a race
 * ========================================================================= */
static int confronta(const void *a, const void *b)
{
    const Ev *x = static_cast<const Ev *>(a), *y = static_cast<const Ev *>(b);
    if (x->t != y->t) return x->t < y->t ? -1 : 1;
    return (int)x->tipo - (int)y->tipo;
}

static bool richiesta(const char *endpoint, uint32_t sessione, std::initializer_list<const char *> campi,
                      ElemCb cb, const char *cosa)
{
    char url[160];
    snprintf(url, sizeof(url), API "%s?session_key=%lu", endpoint, (unsigned long)sessione);
    JsonDocument filtro;
    for (const char *c : campi) filtro[c] = true;
    for (int tentativo = 0; tentativo < 3; ++tentativo) {
        stato(REPLAY_CARICA, "Loading %s...", cosa);
        const int code = scarica(url, filtro, cb);
        if (code == 200) { vTaskDelay(pdMS_TO_TICKS(700)); return true; }   /* free tier: 3 requests/s */
        if (code == 429) vTaskDelay(pdMS_TO_TICKS(30000));
        else             vTaskDelay(pdMS_TO_TICKS(3000));
        if (s_richiestaFerma || s_richiesta >= 0) return false;
    }
    stato(REPLAY_ERRORE, "Couldn't load %s from OpenF1", cosa);
    return false;
}

static bool caricaTracciato(const GaraReplay &gr, int maxIdx)
{
    /* one clean lap of Max (or of the winner): lap 3, away from the start */
    int pil = maxIdx;
    int giro = 3;
    if (pil < 0 || G->inizioGiro[pil][giro] == 0 || G->durata[pil][giro] == 0) {
        pil = -1;
        for (uint8_t i = 0; i < G->nPil && pil < 0; ++i) if (G->inizioGiro[i][giro] && G->durata[i][giro]) pil = i;
    }
    if (pil < 0) return false;
    s_trkInizio = G->inizioGiro[pil][giro];
    const int64_t fine = s_trkInizio + G->durata[pil][giro];
    char da[32], a[32], url[200];
    isoDi(s_trkInizio, da, sizeof(da));
    isoDi(fine, a, sizeof(a));
    snprintf(url, sizeof(url), API "location?session_key=%lu&driver_number=%s&date%%3E=%s&date%%3C=%s",
             (unsigned long)gr.sessione, G->pil[pil].num, da, a);
    memset(s_trk, 0, sizeof(Tracciato));
    JsonDocument filtro;
    filtro["date"] = true;
    filtro["x"] = true;
    filtro["y"] = true;
    stato(REPLAY_CARICA, "Loading the track map...");
    if (scarica(url, filtro, suPosizioneAuto) != 200 || s_trk->n < 30) return false;
    s_trk->chiave = gr.circuito;
    s_trk->tempiVeri = true;
    s_trk->tGiro = (uint16_t)(G->durata[pil][giro] / 10);
    s_trk->completo = true;
    if (dataLock(1000)) {
        s_trk->versione = g_trk->versione + 1;
        memcpy(g_trk, s_trk, sizeof(Tracciato));
        dataUnlock();
    }
    Serial.printf("[REPLAY] track outline: %u points from %s's lap %d\n", s_trk->n, G->pil[pil].tla, giro);
    vTaskDelay(pdMS_TO_TICKS(700));
    return true;
}

static bool caricaGara(uint8_t idx)
{
    const GaraReplay &gr = REPLAY_GARE[idx];
    memset(G, 0, sizeof(Gara));
    s_evPersi = 0;

    if (!richiesta("drivers", gr.sessione, { "driver_number", "name_acronym", "last_name", "team_name", "team_colour" },
                   suPilota, "drivers")) return false;
    if (G->nPil == 0) { stato(REPLAY_ERRORE, "No drivers for this race"); return false; }
    if (!richiesta("laps", gr.sessione, { "driver_number", "lap_number", "date_start", "lap_duration" },
                   suGiro, "laps")) return false;

    /* lap crossings first: the end of lap g is the start of lap g+1. They and the start go into ev[]
       before the position feed, so a full buffer can only drop the less essential events */
    G->via = 0;
    int vincitore = -1;
    for (uint8_t i = 0; i < G->nPil; ++i) {
        const int64_t v = G->inizioGiro[i][1];
        if (v != 0 && (G->via == 0 || v < G->via)) G->via = v;
        for (int g = 1; g <= MAX_GIRI; ++g) {
            if (G->inizioGiro[i][g] == 0) break;
            int64_t fine = G->inizioGiro[i][g + 1];
            if (fine == 0 && G->durata[i][g] > 0) fine = G->inizioGiro[i][g] + G->durata[i][g];
            if (fine == 0) break;
            const uint32_t ms = G->durata[i][g] ? G->durata[i][g] : (uint32_t)(fine - G->inizioGiro[i][g]);
            aggiungiEv(fine, EV_GIRO, i, (int32_t)ms, (uint16_t)g);
            if (g > G->giriTot) G->giriTot = (uint8_t)g;
            if (fine > G->fine) G->fine = fine;
        }
    }
    if (G->via == 0 || G->giriTot == 0) { stato(REPLAY_ERRORE, "No lap data for this race"); return false; }
    /* winner: first across the line on the last lap */
    int64_t primo = 0;
    for (int k = 0; k < G->nEv; ++k) {
        const Ev &e = G->ev[k];
        if (e.tipo == EV_GIRO && e.w == G->giriTot && (primo == 0 || e.t < primo)) { primo = e.t; vincitore = e.pil; }
    }
    aggiungiEv(G->via, EV_VIA, -1, 0, 0);
    G->inizio = G->via - PRIMA_VIA_MS;
    G->fine += DOPO_FINE_MS;

    if (!richiesta("position", gr.sessione, { "date", "driver_number", "position" }, suPosizione, "positions")) return false;
    if (!richiesta("stints", gr.sessione, { "driver_number", "lap_start", "lap_end", "compound", "tyre_age_at_start" },
                   suStint, "tyres")) return false;
    if (!richiesta("pit", gr.sessione, { "date", "driver_number", "pit_duration" }, suPit, "pit stops")) return false;
    if (!richiesta("race_control", gr.sessione, { "date", "lap_number", "category", "flag", "scope", "message" },
                   suDirezione, "race control")) return false;

    qsort(G->ev, G->nEv, sizeof(Ev), confronta);
    Serial.printf("[REPLAY] %s: %u drivers, %u laps, %d events, %d messages, winner %s\n", gr.nome, G->nPil,
                  G->giriTot, G->nEv, G->nRc, vincitore >= 0 ? G->pil[vincitore].tla : "?");
    if (s_evPersi > 0) Serial.printf("[REPLAY] event buffer full: %d events dropped\n", s_evPersi);

    /* map: own outline from OpenF1 (falls back to "not available") */
    int maxIdx = -1;
    for (uint8_t i = 0; i < G->nPil; ++i) if (strcmp(G->pil[i].tla, "VER") == 0) maxIdx = i;
    if (!caricaTracciato(gr, maxIdx)) {
        Serial.println("[REPLAY] no track outline");
        if (dataLock(1000)) {
            const uint32_t v = g_trk->versione;
            memset(g_trk, 0, sizeof(Tracciato));
            g_trk->versione = v + 1;
            dataUnlock();
        }
    }
    return true;
}

/* ===========================================================================
 *  Playback
 * ========================================================================= */
static void ordina(F1Live &L)
{
    for (uint8_t i = 1; i < L.n; ++i) {
        const uint8_t kx = L.p[i].pos == 0 ? 255 : L.p[i].pos;
        if ((L.p[i - 1].pos == 0 ? 255 : L.p[i - 1].pos) <= kx) continue;   /* already in place */
        F1LivePilota x = L.p[i];
        int j = i - 1;
        while (j >= 0 && (L.p[j].pos == 0 ? 255 : L.p[j].pos) > kx) { L.p[j + 1] = L.p[j]; --j; }
        L.p[j + 1] = x;
    }
}

static F1LivePilota *pilotaDi(F1Live &L, uint8_t idx)
{
    if (idx >= G->nPil) return nullptr;
    const char *num = G->pil[idx].num;
    for (uint8_t i = 0; i < L.n; ++i) if (strcmp(L.p[i].num, num) == 0) return &L.p[i];
    return nullptr;
}

static void gommaPer(F1LivePilota &p, uint8_t idx, int giroInCorso)
{
    for (int k = 0; k < G->nStint; ++k) {
        const Stint &s = G->stint[k];
        if (s.pil != idx || giroInCorso < s.lapStart || giroInCorso > s.lapEnd) continue;
        p.gomma = s.gomma;
        p.giriGomma = (uint8_t)(s.eta + (giroInCorso - s.lapStart));
        return;
    }
}

static void fmtSecondi(int64_t ms, char *out, size_t n)
{
    if (ms < 0) ms = 0;
    snprintf(out, n, "+%lld.%03lld", (long long)(ms / 1000), (long long)(ms % 1000));
}

static void fmtGiro(uint32_t ms, char *out, size_t n)
{
    snprintf(out, n, "%lu:%02lu.%03lu", (unsigned long)(ms / 60000), (unsigned long)((ms / 1000) % 60),
             (unsigned long)(ms % 1000));
}

static void azzera(const GaraReplay &gr)
{
    F1Live &L = *s_L;
    memset(&L, 0, sizeof(F1Live));
    L.connesso = true;
    L.replay = true;
    L.velocita = s_velocita;
    snprintf(L.meeting, sizeof(L.meeting), "%s 2026", gr.nome);
    snprintf(L.sessione, sizeof(L.sessione), "Race");
    snprintf(L.tipo, sizeof(L.tipo), "Race");
    snprintf(L.stato, sizeof(L.stato), "Inactive");
    L.pista = 1;
    L.giriTot = G->giriTot;
    L.giro = 0;
    L.circuito = gr.circuito;
    L.n = G->nPil;
    for (uint8_t i = 0; i < G->nPil; ++i) {
        F1LivePilota &p = L.p[i];
        memset(&p, 0, sizeof(p));
        const Pil &d = G->pil[i];
        memcpy(p.num, d.num, sizeof(p.num));
        memcpy(p.tla, d.tla, sizeof(p.tla));
        memcpy(p.cognome, d.cognome, sizeof(p.cognome));
        memcpy(p.team, d.team, sizeof(p.team));
        p.colore = d.colore;
        gommaPer(p, i, 1);
    }
    for (int g = 0; g < MAX_GIRI + 2; ++g) { s_primo[g] = 0; s_ultimo[g] = 0; }
    for (int i = 0; i < MAX_PIL; ++i) { s_passaggio[i] = 0; s_pitFine[i] = 0; }
    s_giriLeader = 0;
    s_prossimo = 0;
}

/* applies one event; silenzioso = while seeking (no alerts, no arrows) */
static void applica(const Ev &e, bool silenzioso)
{
    F1Live &L = *s_L;
    const uint32_t ora = millis();
    switch (e.tipo) {
        case EV_VIA:
            snprintf(L.stato, sizeof(L.stato), "Started");
            L.giro = 1;
            if (!silenzioso) notifica(NOT_F1, SND_COUNT, "REPLAY  %s: lights out!", L.meeting);
            break;
        case EV_POS: {
            F1LivePilota *p = pilotaDi(L, e.pil);
            if (p == nullptr || p->pos == (uint8_t)e.v) break;
            if (!silenzioso && p->pos > 0 && strcmp(L.stato, "Started") == 0) {
                p->delta = (int8_t)((int)p->pos - e.v);
                p->deltaMs = ora | 1;
            }
            p->pos = (uint8_t)e.v;
            ordina(L);
            break;
        }
        case EV_GIRO: {
            F1LivePilota *p = pilotaDi(L, e.pil);
            const int g = e.w;
            if (p == nullptr || g < 1 || g > MAX_GIRI) break;
            p->giri = (uint8_t)g;
            if (g > s_giriLeader) s_giriLeader = (uint8_t)g;
            /* gap and interval at the line */
            if (s_primo[g] == 0) {
                s_primo[g] = e.t;
                p->gap[0] = 0;
                p->intervallo[0] = 0;
            } else {
                if (s_giriLeader > g) snprintf(p->gap, sizeof(p->gap), "+%u LAP%s", s_giriLeader - g, s_giriLeader - g > 1 ? "S" : "");
                else                  fmtSecondi(e.t - s_primo[g], p->gap, sizeof(p->gap));
                fmtSecondi(e.t - s_ultimo[g], p->intervallo, sizeof(p->intervallo));
            }
            s_ultimo[g] = e.t;
            s_passaggio[e.pil] = e.t;
            /* last and best lap */
            const uint32_t ms = (uint32_t)e.v;
            if (ms > 30000 && ms < 400000) {
                fmtGiro(ms, p->ultimo, sizeof(p->ultimo));
                if (g > 1 && (p->miglioreMs == 0 || ms < p->miglioreMs)) {
                    p->miglioreMs = ms;
                    snprintf(p->migliore, sizeof(p->migliore), "%s", p->ultimo);
                }
                p->giroMs = ms / L.velocita;
            }
            gommaPer(*p, e.pil, g + 1);
            /* the map places the car from this crossing */
            p->passaggioMs = (ora - (uint32_t)((s_t - e.t) / L.velocita)) | 1;
            L.giro = (uint8_t)min<int>(s_giriLeader + 1, L.giriTot);
            if (g == L.giriTot && s_primo[g] == e.t) {
                snprintf(L.stato, sizeof(L.stato), "Finished");
                if (!silenzioso) notifica(NOT_F1, SND_COUNT, "REPLAY  Chequered flag: %s %s wins the %s",
                                          p->tla, p->cognome, L.meeting);
            }
            break;
        }
        case EV_PIT_IN: {
            F1LivePilota *p = pilotaDi(L, e.pil);
            if (p == nullptr) break;
            p->inPit = true;
            p->pit++;
            break;
        }
        case EV_PIT_OUT: {
            F1LivePilota *p = pilotaDi(L, e.pil);
            if (p != nullptr) p->inPit = false;
            break;
        }
        case EV_RC: {
            const Rc &r = G->rc[e.v];
            snprintf(L.messaggio, sizeof(L.messaggio), "%s", r.msg);
            if (r.pista != 0 && r.pista != L.pista) {
                if (!silenzioso) {
                    if (r.pista == 4)      notifica(NOT_F1, SND_COUNT, "REPLAY  SAFETY CAR - lap %u", L.giro);
                    else if (r.pista == 6) notifica(NOT_F1, SND_COUNT, "REPLAY  VIRTUAL SAFETY CAR - lap %u", L.giro);
                    else if (r.pista == 5) notifica(NOT_F1, SND_COUNT, "REPLAY  RED FLAG - lap %u", L.giro);
                }
                /* "track clear" only ends the safety car, it does not paint a green chip over a red flag */
                if (!(r.pista == 1 && L.pista == 5 && strstr(r.msg, "CLEAR") != nullptr)) L.pista = r.pista;
            }
            if (r.bandiera && strcmp(L.stato, "Finished") != 0 && s_giriLeader >= L.giriTot) {
                snprintf(L.stato, sizeof(L.stato), "Finished");
            }
            break;
        }
        default:
            break;
    }
}

/* stopped cars: no crossing for much longer than a lap, outside red flags.
 * Returns true if at least one car was just marked as retired. */
static bool ritiri()
{
    F1Live &L = *s_L;
    if (strcmp(L.stato, "Inactive") == 0 || L.pista == 5) return false;
    bool cambiato = false;
    int64_t giroRif = 0;
    for (uint8_t i = 0; i < L.n; ++i) if (L.p[i].pos == 1) giroRif = (int64_t)L.p[i].giroMs * L.velocita;
    if (giroRif < 60000) giroRif = 100000;
    for (uint8_t i = 0; i < G->nPil; ++i) {
        F1LivePilota *p = pilotaDi(L, i);
        if (p == nullptr || p->ritirato) continue;
        const bool finito = s_giriLeader >= L.giriTot && p->giri >= L.giriTot - 3 && s_passaggio[i] >= s_primo[L.giriTot];
        if (finito) continue;
        const int64_t ultimo = s_passaggio[i] ? s_passaggio[i] : G->via;
        if (s_t - ultimo > giroRif * 5 / 2 + 30000) {
            p->ritirato = true;
            p->inPit = false;
            cambiato = true;
        }
    }
    return cambiato;
}

static void vaiA(const GaraReplay &gr, int64_t t)
{
    azzera(gr);
    s_t = t;
    while (s_prossimo < G->nEv && G->ev[s_prossimo].t <= t) applica(G->ev[s_prossimo++], true);
    ritiri();
    s_tRif = t;
    s_msRif = millis();
}

/* copies the replay state to the UI; false if the lock was not obtained */
static bool pubblica()
{
    if (!dataLock(500)) return false;
    const uint32_t v = g_replay->versione;
    memcpy(g_replay, s_L, sizeof(F1Live));
    g_replay->versione = v + 1;
    g_replay->aggMs = millis();
    dataUnlock();
    return true;
}

static void pubblicaMessaggio(const GaraReplay *gr, const char *msg)
{
    if (!dataLock(500)) return;
    const uint32_t v = g_replay->versione;
    memset(g_replay, 0, sizeof(F1Live));
    g_replay->replay = true;
    g_replay->velocita = s_velocita;
    if (gr != nullptr) snprintf(g_replay->meeting, sizeof(g_replay->meeting), "%s 2026", gr->nome);
    snprintf(g_replay->sessione, sizeof(g_replay->sessione), "Race");
    snprintf(g_replay->tipo, sizeof(g_replay->tipo), "Race");
    snprintf(g_replay->messaggio, sizeof(g_replay->messaggio), "%s", msg);
    g_replay->versione = v + 1;
    dataUnlock();
}

static void aggiornaStato(int8_t gara, FaseReplay fase, bool sospeso)
{
    portENTER_CRITICAL(&s_mux);
    s_stato.gara = gara;
    s_stato.fase = fase;
    s_stato.velocita = s_velocita;
    s_stato.giro = s_L->giro;
    s_stato.giriTot = s_L->giriTot;
    s_stato.sospeso = sospeso;
    portEXIT_CRITICAL(&s_mux);
}

void replayTask(void *arg)
{
    (void)arg;
    G   = static_cast<Gara *>(heap_caps_calloc(1, sizeof(Gara), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_L = static_cast<F1Live *>(heap_caps_calloc(1, sizeof(F1Live), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    s_trk = static_cast<Tracciato *>(heap_caps_calloc(1, sizeof(Tracciato), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (G == nullptr || s_L == nullptr || s_trk == nullptr) {
        Serial.println("[REPLAY] no PSRAM, replay disabled");
        vTaskDelete(nullptr);
        return;
    }
    Serial.printf("[REPLAY] race buffer %u KB in PSRAM\n", (unsigned)(sizeof(Gara) / 1024));

    int8_t   gara = -1;          /* loaded race */
    int8_t   scelta = -1;        /* race the user (or the boot) asked for */
    bool     caricata = false;
    bool     sospeso = false;
    uint32_t liveFinitoMs = 0;
    uint8_t  velocita = s_velocita;
    bool     daPubblicare = false;   /* s_L changed since the last successful pubblica() */

    while (true) {
        /* ---- requests ---- */
        if (s_richiestaFerma) {
            s_richiestaFerma = false;
            s_richiesta = -1;
            scelta = -1;
            caricata = false;
            sospeso = false;
            s_attivo = false;
            aggiornaStato(-1, REPLAY_FERMO, false);
            stato(REPLAY_FERMO, "Replay stopped");
            if (dataLock(500)) { g_replay->versione++; dataUnlock(); }
            f1LiveRipristinaTracciato();
        }
        if (s_richiesta >= 0) {
            scelta = s_richiesta;
            s_richiesta = -1;
            caricata = false;
            sospeso = false;
        }

        /* ---- a live session has priority ---- */
        if (scelta >= 0 && f1LiveSessioneAttiva()) {
            if (!sospeso) {
                sospeso = true;
                s_attivo = false;
                aggiornaStato(scelta, REPLAY_FERMO, true);
                stato(REPLAY_FERMO, "Paused: a live session is on");
                f1LiveRipristinaTracciato();
            }
            liveFinitoMs = millis();
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        if (sospeso) {
            /* resume 10 minutes after the live session ends */
            if (millis() - liveFinitoMs < 600000) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
            sospeso = false;
            caricata = false;
        }

        if (scelta < 0 || !reteOk()) {
            vTaskDelay(pdMS_TO_TICKS(300));
            continue;
        }

        const GaraReplay &gr = REPLAY_GARE[scelta];

        /* ---- loading ---- */
        if (!caricata || gara != scelta) {
            s_attivo = true;
            gara = scelta;
            aggiornaStato(gara, REPLAY_CARICA, false);
            pubblicaMessaggio(&gr, "Loading the replay from OpenF1...");
            if (!caricaGara((uint8_t)gara)) {
                if (s_richiesta >= 0 || s_richiestaFerma) continue;
                aggiornaStato(gara, REPLAY_ERRORE, false);
                pubblicaMessaggio(&gr, "Couldn't load the replay. Retrying in 1 minute.");
                for (int i = 0; i < 600 && s_richiesta < 0 && !s_richiestaFerma; ++i) vTaskDelay(pdMS_TO_TICKS(100));
                continue;
            }
            caricata = true;
            s_finito = false;
            vaiA(gr, G->inizio);
            stato(REPLAY_IN_CORSO, "%s: %u laps", gr.nome, G->giriTot);
            daPubblicare = true;         /* published below, in this same pass */
        }

        /* ---- controls ---- */
        if (s_velocita != velocita) {
            /* keep the replay clock where it is, change how fast it runs */
            s_tRif = s_t;
            s_msRif = millis();
            velocita = s_velocita;
            s_L->velocita = velocita;
            for (uint8_t i = 0; i < s_L->n; ++i) {
                F1LivePilota &p = s_L->p[i];
                const int idx = indicePilota(atoi(p.num));
                if (idx < 0) continue;
                /* lap time for the map, scaled to the new speed */
                const uint8_t g = p.giri;
                if (g >= 1 && g <= MAX_GIRI && G->durata[idx][g]) p.giroMs = G->durata[idx][g] / velocita;
                if (s_passaggio[idx]) p.passaggioMs = (millis() - (uint32_t)((s_t - s_passaggio[idx]) / velocita)) | 1;
            }
            daPubblicare = true;
        }
        if (s_richiestaDaCapo) {
            s_richiestaDaCapo = false;
            vaiA(gr, G->inizio);
            s_finito = false;
            daPubblicare = true;
        }
        if (s_richiestaFinale) {
            s_richiestaFinale = false;
            /* 5 laps from the end, as the leader crosses the line */
            const int g = G->giriTot > 5 ? G->giriTot - 5 : 1;
            int64_t t = G->via;
            for (int k = 0; k < G->nEv; ++k) {
                if (G->ev[k].tipo == EV_GIRO && G->ev[k].w == g) { t = G->ev[k].t - 3000; break; }
            }
            vaiA(gr, t);
            s_finito = false;
            daPubblicare = true;
        }

        /* ---- clock and events ---- */
        s_t = s_tRif + (int64_t)(millis() - s_msRif) * velocita;
        while (s_prossimo < G->nEv && G->ev[s_prossimo].t <= s_t) {
            applica(G->ev[s_prossimo++], false);
            daPubblicare = true;
        }
        static uint32_t ultimoRitiri = 0;
        if (millis() - ultimoRitiri > 1000) { if (ritiri()) daPubblicare = true; ultimoRitiri = millis(); }
        /* publish only when something changed; the overtaking arrows and the
         * map positions move with time by themselves: the UI handles that.
         * A failed publish (lock busy) stays pending and is retried next pass. */
        if (daPubblicare && pubblica()) daPubblicare = false;

        if (s_t >= G->fine) {
            if (!s_finito) {
                s_finito = true;
                s_fineMs = millis();
                aggiornaStato(gara, REPLAY_FINITO, false);
            } else if (millis() - s_fineMs >= PAUSA_FINE_MS) {
                s_finito = false;
                vaiA(gr, G->inizio);         /* loop: start again */
                daPubblicare = true;         /* published in the next pass */
            }
        } else {
            aggiornaStato(gara, REPLAY_IN_CORSO, false);
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
