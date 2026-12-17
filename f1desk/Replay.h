/* ============================================================================
 *  Replay - plays a finished race from OpenF1's free history through the LIVE
 *  and MAP pages, as if it were live.
 *
 *  The race is downloaded once (gzip) and kept in PSRAM; gaps and intervals
 *  are worked out from the lap crossing times, so no large feed is streamed.
 *  The track outline comes from OpenF1's car positions for one of Max's laps,
 *  so it works on any circuit. A live session always takes priority: the
 *  replay stops when one starts and resumes after it ends.
 * ========================================================================== */
#pragma once

#include <Arduino.h>

struct GaraReplay {
    uint32_t    sessione;    /* OpenF1 session_key */
    uint16_t    circuito;    /* OpenF1/F1 circuit key */
    const char *nome;        /* "Abu Dhabi GP" */
    const char *data;        /* "Dec 6, 2026" */
    const char *luogo;       /* "Yas Marina" */
    const char *nota;        /* one line about the race */
};
extern const GaraReplay REPLAY_GARE[];
extern const uint8_t    N_REPLAY;
static constexpr uint8_t REPLAY_PREDEFINITA = 4;   /* Abu Dhabi, the season finale */

enum FaseReplay : uint8_t { REPLAY_FERMO = 0, REPLAY_CARICA, REPLAY_IN_CORSO, REPLAY_FINITO, REPLAY_ERRORE };

struct StatoReplay {
    int8_t     gara;         /* index into REPLAY_GARE, -1 none */
    FaseReplay fase;
    uint8_t    velocita;
    uint8_t    giro, giriTot;
    bool       sospeso;      /* paused for a live session */
    char       messaggio[80];
};

/* requests from the UI: non-blocking, carried out by the replay task */
void replayAvvia(uint8_t gara);
void replayFerma();
void replaySetVelocita(uint8_t v);   /* 1, 4 or 16 */
void replayVaiFinale();              /* jump to the last 5 laps */
void replayDaCapo();                 /* back to the start */
void replayStato(StatoReplay &out);

void replayTask(void *arg);
