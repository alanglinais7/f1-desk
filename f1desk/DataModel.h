/* ============================================================================
 *  DataModel - state shared between the network tasks and the LVGL task
 *  Everything in RAM (the large structures in PSRAM).
 *  Every block has a "versione" counter: the UI redraws only if it changes.
 * ========================================================================== */
#pragma once

#include <Arduino.h>
#include <time.h>
#include "AppConfig.h"

/* =========================== FORMULA 1 =================================== */
struct F1PilotaClass {
    uint8_t  pos;
    char     codice[4];
    char     cognome[24];
    char     team[24];
    uint32_t colore;
    float    punti;
    uint8_t  vittorie;
};

struct F1TeamClass {
    uint8_t  pos;
    char     nome[24];
    uint32_t colore;
    float    punti;
    uint8_t  vittorie;
};

struct F1Risultato {
    uint8_t  pos;
    char     codice[4];
    char     cognome[24];
    char     team[24];
    uint32_t colore;
    uint8_t  griglia;
    uint8_t  giri;
    char     tempo[20];       /* "1:38:02.339", "+0.196", "+1 Lap", "Retired" */
    float    punti;
    bool     giroVeloce;
};

struct F1Sessione {
    char     nome[16];
    time_t   inizio;          /* UTC */
    uint16_t durataMin;       /* 0 = the usual (race 3 h, others 90 min) */
};

struct F1Dati {
    char          stagione[6];
    uint8_t       round;
    uint8_t       nPiloti;
    F1PilotaClass piloti[26];
    uint8_t       nTeam;
    F1TeamClass   team[12];

    char          garaNome[48];
    char          garaData[12];
    uint8_t       nRis;
    F1Risultato   ris[26];

    char          prossimoNome[48];
    char          prossimoLuogo[48];
    uint8_t       nSessioni;
    F1Sessione    sessioni[6];
    bool          prossimoStimato;  /* off-season fallback: times not confirmed */

    uint32_t      versione;
    bool          ok;
};

struct F1LivePilota {
    char     num[4];
    char     tla[4];
    char     cognome[20];
    char     team[24];
    uint32_t colore;
    uint8_t  pos;
    char     gap[14];
    char     intervallo[14];
    char     ultimo[12];
    char     migliore[12];
    uint32_t miglioreMs;      /* best lap ms, 0 = none */
    uint8_t  giri;
    uint8_t  pit;
    bool     inPit;
    bool     ritirato;
    bool     fermo;
    int8_t   delta;           /* positions gained (+) or lost (-) */
    uint32_t deltaMs;
    /* tyres (TimingAppData) */
    uint8_t  stint;           /* index of the current stint                */
    char     gomma;           /* S M H I W, '?' unknown, 0 = no data       */
    uint8_t  giriGomma;
    bool     gommaNuova;
    /* to estimate the position on track: Position.z of the live timing needs
     * an F1 TV subscription, so the last crossing of the line is used       */
    uint32_t passaggioMs;     /* millis() of the last crossing, 0 = unknown */
    uint32_t giroMs;          /* last lap time in ms                        */
};

/* circuit outline (MultiViewer), saved in NVS: one per circuit.
 * t[] = reference time from the finish line to that point (hundredths of s) or,
 * if the circuit does not provide it, the distance covered; tGiro = t[n-1]. */
#define TRK_MAX 800
struct Tracciato {
    uint16_t chiave;          /* Meeting.Circuit.Key                        */
    uint16_t n;
    bool     completo;        /* outline available                          */
    bool     tempiVeri;       /* t[] in hundredths of a second              */
    int16_t  x[TRK_MAX];
    int16_t  y[TRK_MAX];
    uint16_t t[TRK_MAX];
    uint16_t tGiro;
    uint32_t versione;
};

struct F1Live {
    bool         connesso;
    char         meeting[48];
    char         sessione[24];
    char         tipo[16];      /* "Race", "Qualifying", "Practice" */
    char         stato[16];     /* "Started", "Finished", "Inactive", "Aborted" */
    uint8_t      giro;
    uint8_t      giriTot;
    uint8_t      pista;         /* 1 green 2 yellow 4 SC 5 red 6 VSC 7 VSC ending */
    char         messaggio[96]; /* last race control message */
    time_t       inizio;        /* UTC */
    time_t       fine;
    uint8_t      n;
    F1LivePilota p[24];
    uint16_t     circuito;      /* Meeting.Circuit.Key */
    bool         replay;        /* filled by the replay player, not the live feed */
    uint8_t      velocita;      /* replay speed (1, 4, 16) */
    uint32_t     versione;
    uint32_t     aggMs;
};

/* =========================== INSTANCES =================================== */
extern F1Dati       *g_f1;
extern F1Live       *g_f1live;    /* F1's live timing feed */
extern F1Live       *g_replay;    /* the replay player (Replay.cpp) */
extern Tracciato    *g_trk;

/* What the LIVE and MAP pages show: the replay while one is playing, otherwise
 * the live feed. Call with dataLock() held. */
F1Live *liveVisibile();
bool    replayInCorso();          /* set by Replay.cpp */

void initDataModel();
bool dataLock(int timeoutMs);
void dataUnlock();

void        setWifiStatusText(const char *text);
const char *getWifiStatusText();

/* =========================== HELPER ====================================== */
/* UTF-8 -> ASCII: the LVGL Montserrat fonts only have ASCII characters */
void   asciiFold(const char *in, char *out, size_t n);
/* "2026-10-10T13:00Z", "2026-10-10T13:00:00Z", "2026-10-04T15:00:00" -> UTC epoch */
time_t parseIsoUtc(const char *iso);
/* "08:00:00" or "-04:00:00" -> seconds */
long   parseOffset(const char *s);
/* "Sat Dec 14" in local time */
void   fmtGiorno(time_t t, char *out, size_t n);
/* "8:45 PM" or "20:45" in local time (see setOra12) */
void   fmtOra(time_t t, char *out, size_t n);
/* 12-hour clock for fmtOra and the header */
void   setOra12(bool on);
bool   ora12();
/* key of the local day YYYYMMDD */
uint32_t chiaveGiorno(time_t t);
/* "1:35.631" -> 95631 ms, 0 if not valid */
uint32_t tempoGiroMs(const char *s);
/* team colour from id/name (Jolpica or F1) */
uint32_t coloreTeam(const char *idONome);
/* true if the system clock is already synchronised via NTP */
bool   orologioValido();
