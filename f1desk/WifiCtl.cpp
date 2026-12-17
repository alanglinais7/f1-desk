#include "WifiCtl.h"

#include <WiFi.h>
#include <time.h>
#include "DataModel.h"
#include "Settings.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static constexpr uint8_t MAX_RETI = 20;
static ReteTrovata       s_reti[MAX_RETI];
static uint8_t           s_nReti = 0;
static SemaphoreHandle_t s_mutex = nullptr;
static volatile bool     s_scansione = false;      /* requested */
static volatile bool     s_scansioneInCorso = false;
static volatile bool     s_riconnetti = false;
static volatile bool     s_maiConnesso = false;
static volatile uint32_t s_inizioTentativo = 0;    /* millis() when it started trying, 0 = connected */
static bool              s_ntpAvviato = false;

void wifiRichiediScansione() { s_scansione = true; s_scansioneInCorso = true; }
bool wifiScansioneInCorso()  { return s_scansioneInCorso; }
void wifiRiconnetti()        { s_riconnetti = true; }
bool wifiConnesso()          { return WiFi.status() == WL_CONNECTED; }
bool wifiMaiConnesso()       { return s_maiConnesso; }
uint32_t wifiMsSenzaRete()
{
    const uint32_t t0 = s_inizioTentativo;
    if (t0 == 0) return 0;
    const int32_t d = (int32_t)(millis() - t0);     /* t0 may be 1 ms ahead (| 1) */
    return d > 0 ? (uint32_t)d : 0;
}

uint8_t wifiRisultati(ReteTrovata *out, uint8_t max)
{
    if (s_mutex == nullptr || xSemaphoreTake(s_mutex, pdMS_TO_TICKS(50)) != pdTRUE) return 0;
    const uint8_t n = s_nReti < max ? s_nReti : max;
    memcpy(out, s_reti, n * sizeof(ReteTrovata));
    xSemaphoreGive(s_mutex);
    return n;
}

static void testoStato()
{
    char text[80];
    if (WiFi.status() == WL_CONNECTED) {
        static int8_t   rssi = 0;
        static uint32_t ultimoRssi = 0;
        if (ultimoRssi == 0 || millis() - ultimoRssi >= 60000) {
            rssi = (int8_t)WiFi.RSSI();
            ultimoRssi = millis() | 1;
        }
        snprintf(text, sizeof(text), "%s   %d dBm", imp().ssid, rssi);
    } else if (!wifiConfigurato()) {
        snprintf(text, sizeof(text), "WiFi not set up");
    } else {
        snprintf(text, sizeof(text), "connecting to %s...", imp().ssid);
    }
    setWifiStatusText(text);
}

static void collega()
{
    if (!wifiConfigurato()) return;
    WiFi.begin(imp().ssid, imp().password);
    if (s_inizioTentativo == 0) s_inizioTentativo = millis() | 1;
}

void wifiAvvia()
{
    if (s_mutex == nullptr) s_mutex = xSemaphoreCreateMutex();
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.setHostname("f1desk");
    collega();
    testoStato();
}

static void scansiona()
{
    /* a scan fails while the station is still trying to join a network */
    if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false);
    vTaskDelay(pdMS_TO_TICKS(100));
    const int16_t n = WiFi.scanNetworks(false, false);
    ReteTrovata tmp[MAX_RETI];
    uint8_t k = 0;
    for (int16_t i = 0; i < n && k < MAX_RETI; ++i) {
        const String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) continue;                       /* hidden network */
        bool doppia = false;
        for (uint8_t j = 0; j < k; ++j) if (strcmp(tmp[j].ssid, ssid.c_str()) == 0) doppia = true;
        if (doppia) continue;                                    /* same network, other access point */
        snprintf(tmp[k].ssid, sizeof(tmp[k].ssid), "%s", ssid.c_str());
        tmp[k].rssi = (int8_t)WiFi.RSSI(i);
        tmp[k].protetta = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
        k++;
    }
    WiFi.scanDelete();
    /* strongest first (the scan is already sorted, duplicates removed) */
    if (xSemaphoreTake(s_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        memcpy(s_reti, tmp, k * sizeof(ReteTrovata));
        s_nReti = k;
        xSemaphoreGive(s_mutex);
    }
    Serial.printf("[WIFI] scan: %d networks\n", k);
    if (WiFi.status() != WL_CONNECTED) collega();
}

void wifiTask(void *arg)
{
    (void)arg;
    uint32_t ultimoRiprova = millis();
    while (true) {
        if (s_scansione) {
            s_scansione = false;
            scansiona();
            s_scansioneInCorso = false;
        }
        if (s_riconnetti) {
            s_riconnetti = false;
            Serial.printf("[WIFI] connecting to the saved network\n");
            WiFi.disconnect(false, false);
            vTaskDelay(pdMS_TO_TICKS(300));
            s_inizioTentativo = millis() | 1;       /* new network: count from now */
            collega();
            ultimoRiprova = millis();
        }

        if (WiFi.status() == WL_CONNECTED) {
            if (s_inizioTentativo != 0) {
                Serial.printf("[WIFI] connected, IP %s\n", WiFi.localIP().toString().c_str());
                s_inizioTentativo = 0;
            }
            s_maiConnesso = true;
            if (!s_ntpAvviato) {
                /* time zone from the settings, with automatic daylight saving */
                configTzTime(FUSI[imp().fuso].posix, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
                s_ntpAvviato = true;
            }
        } else if (wifiConfigurato()) {
            if (s_inizioTentativo == 0) s_inizioTentativo = millis() | 1;
            /* the driver retries by itself; start over every 30 s in case it gave up */
            if (millis() - ultimoRiprova >= 30000) {
                ultimoRiprova = millis();
                WiFi.disconnect(false, false);
                vTaskDelay(pdMS_TO_TICKS(100));
                collega();
            }
        }
        testoStato();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
