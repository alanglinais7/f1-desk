/* ============================================================================
 *  Settings - chosen on the device's setup screen, saved in NVS
 *  (namespace "f1desk"), so they survive reboots and updates.
 * ========================================================================== */
#pragma once

#include <Arduino.h>

struct Impostazioni {
    char     ssid[33];
    char     password[65];
    uint8_t  fuso;          /* index into FUSI[] */
    bool     ora12;         /* 12-hour clock */
    bool     notte;         /* screen off at night */
    uint8_t  notteDa;       /* hour the night starts (local), e.g. 23 */
    uint8_t  notteA;        /* hour the night ends, e.g. 7 */
    uint16_t standbyMin;    /* minutes without touches before standby, 0 = never */
};

struct Fuso {
    const char *nome;       /* shown in the setup list */
    const char *posix;      /* POSIX TZ string, daylight saving included */
    bool        ora12;      /* usual clock format there */
};
extern const Fuso FUSI[];
extern const uint8_t N_FUSI;

/* loads from NVS (falls back to secrets.h for the WiFi during development) */
void          impostazioniCarica();
void          impostazioniSalva();
Impostazioni &imp();
/* applies time zone, clock format, night mode and standby */
void          impostazioniApplica();
/* true if a WiFi network is configured (setup done or secrets.h present) */
bool          wifiConfigurato();
