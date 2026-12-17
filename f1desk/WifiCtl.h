/* ============================================================================
 *  WifiCtl - WiFi connection, network scan for the setup screen, header text
 * ========================================================================== */
#pragma once

#include <Arduino.h>

struct ReteTrovata {
    char   ssid[33];
    int8_t rssi;
    bool   protetta;
};

void wifiAvvia();                  /* call once in setup(), after the settings */
void wifiTask(void *arg);

void wifiRichiediScansione();
bool wifiScansioneInCorso();
/* copies the last scan (strongest first); returns how many */
uint8_t wifiRisultati(ReteTrovata *out, uint8_t max);
/* connect again with the network saved in the settings */
void wifiRiconnetti();

bool     wifiConnesso();
bool     wifiMaiConnesso();        /* true once connected at least once since boot */
uint32_t wifiMsSenzaRete();        /* how long it has been trying, 0 if connected */
