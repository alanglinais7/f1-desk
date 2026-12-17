/* ============================================================================
 *  Ota - updates from GitHub Releases
 *
 *  Once a day (and on request from the setup screen) the board reads
 *  version.txt from the latest release; if it is newer than FW_VERSION it
 *  installs f1desk.bin from the same release and restarts. A new version is
 *  confirmed only after it has run for a minute: if it crashes before that,
 *  the bootloader goes back to the previous one by itself.
 * ========================================================================== */
#pragma once

#include <Arduino.h>

void otaTask(void *arg);
void otaControllaOra();                 /* check now (setup screen button) */
void otaStato(char *out, size_t n);     /* one line for the setup screen */
