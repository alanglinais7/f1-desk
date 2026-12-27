/* ============================================================================
 *  Clients - network tasks
 *
 *    f1Task       api.jolpi.ca             (standings, last race, calendar)
 *    f1LiveTask   livetiming.formula1.com  (SignalR Core over WebSocket, real time)
 * ========================================================================== */
#pragma once

#include <Arduino.h>

/* HTTPS GET, body in out. Returns the HTTP code (or negative on error).
 * gzip = ask for a compressed reply (the caller unzips it). Waits for data
 * politely (yields), unlike HTTPClient::writeToStream on a slow link. */
int  httpGet(const String &url, String &out, bool gzip = false);

/* fills g_f1 from the NVS cache (call at boot, before the network) */
void f1CaricaCache();
void f1Task(void *arg);
void f1LiveTask(void *arg);
/* after a replay: reload the outline of the live feed's circuit */
void f1LiveRipristinaTracciato();
/* true while a live session (not a replay) is running */
bool f1LiveSessioneAttiva();

/* true if the WiFi is connected and the clock is synchronised */
bool reteOk();

/* only one HTTPS/TLS connection opened at a time */
void reteInit();             /* creates the network mutex: call in setup() before the tasks */
bool reteLock(uint32_t timeoutMs);
void reteUnlock();
