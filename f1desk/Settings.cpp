#include "Settings.h"

#include <Preferences.h>
#include <time.h>
#include "AppConfig.h"
#include "BoardLvgl.h"
#include "DataModel.h"

const Fuso FUSI[] = {
    { "US Pacific (Los Angeles)",   "PST8PDT,M3.2.0,M11.1.0",            true  },
    { "US Mountain (Denver)",       "MST7MDT,M3.2.0,M11.1.0",            true  },
    { "US Arizona (Phoenix)",       "MST7",                              true  },
    { "US Central (Chicago)",       "CST6CDT,M3.2.0,M11.1.0",            true  },
    { "US Eastern (New York)",      "EST5EDT,M3.2.0,M11.1.0",            true  },
    { "Alaska",                     "AKST9AKDT,M3.2.0,M11.1.0",          true  },
    { "Hawaii",                     "HST10",                             true  },
    { "Canada Atlantic (Halifax)",  "AST4ADT,M3.2.0,M11.1.0",            true  },
    { "Mexico City",                "CST6",                              false },
    { "Brazil (Sao Paulo)",         "<-03>3",                            false },
    { "UK / Ireland",               "GMT0BST,M3.5.0/1,M10.5.0",          false },
    { "Central Europe (NL, DE, IT)", "CET-1CEST,M3.5.0,M10.5.0/3",       false },
    { "Eastern Europe (Finland)",   "EET-2EEST,M3.5.0/3,M10.5.0/4",      false },
    { "Gulf (Dubai)",               "<+04>-4",                           false },
    { "India",                      "IST-5:30",                          false },
    { "Singapore / Malaysia",       "<+08>-8",                           false },
    { "Japan",                      "JST-9",                             false },
    { "Australia East (Sydney)",    "AEST-10AEDT,M10.1.0,M4.1.0/3",      false },
    { "New Zealand",                "NZST-12NZDT,M9.5.0,M4.1.0/3",       false },
    { "UTC",                        "UTC0",                              false },
};
const uint8_t N_FUSI = sizeof(FUSI) / sizeof(FUSI[0]);

static Impostazioni g_imp = { "", "", 0, true, true, 23, 7, (uint16_t)(SCREEN_TIMEOUT_MS / 60000) };

Impostazioni &imp() { return g_imp; }

void impostazioniCarica()
{
    Preferences p;
    if (p.begin("f1desk", true)) {
        p.getString("ssid", g_imp.ssid, sizeof(g_imp.ssid));
        p.getString("pass", g_imp.password, sizeof(g_imp.password));
        g_imp.fuso       = p.getUChar("fuso", g_imp.fuso);
        g_imp.ora12      = p.getBool("ora12", g_imp.ora12);
        g_imp.notte      = p.getBool("notte", g_imp.notte);
        g_imp.notteDa    = p.getUChar("notteDa", g_imp.notteDa);
        g_imp.notteA     = p.getUChar("notteA", g_imp.notteA);
        g_imp.standbyMin = p.getUShort("standby", g_imp.standbyMin);
        p.end();
    }
    if (g_imp.fuso >= N_FUSI) g_imp.fuso = 0;
    if (g_imp.notteDa > 23) g_imp.notteDa = 23;
    if (g_imp.notteA > 23) g_imp.notteA = 7;
    /* development fallback: the network in secrets.h, never written to NVS */
    if (g_imp.ssid[0] == 0 && strcmp(WIFI_SSID, "YOUR_NETWORK") != 0) {
        snprintf(g_imp.ssid, sizeof(g_imp.ssid), "%s", WIFI_SSID);
        snprintf(g_imp.password, sizeof(g_imp.password), "%s", WIFI_PASSWORD);
    }
    Serial.printf("[SETTINGS] wifi %s, zone %s, %s clock, night %s %02u-%02u, standby %u min\n",
                  g_imp.ssid[0] ? "set" : "NOT set", FUSI[g_imp.fuso].nome, g_imp.ora12 ? "12h" : "24h",
                  g_imp.notte ? "on" : "off", g_imp.notteDa, g_imp.notteA, g_imp.standbyMin);
}

void impostazioniSalva()
{
    Preferences p;
    if (!p.begin("f1desk", false)) return;
    p.putString("ssid", g_imp.ssid);
    p.putString("pass", g_imp.password);
    p.putUChar("fuso", g_imp.fuso);
    p.putBool("ora12", g_imp.ora12);
    p.putBool("notte", g_imp.notte);
    p.putUChar("notteDa", g_imp.notteDa);
    p.putUChar("notteA", g_imp.notteA);
    p.putUShort("standby", g_imp.standbyMin);
    p.end();
}

void impostazioniApplica()
{
    setenv("TZ", FUSI[g_imp.fuso].posix, 1);
    tzset();
    setOra12(g_imp.ora12);
    if (lvglLock(500)) {
        boardSetScreenTimeoutMs((uint32_t)g_imp.standbyMin * 60000UL);
        boardSetNightMode(g_imp.notte, g_imp.notteDa, g_imp.notteA);
        lvglUnlock();
    }
}

bool wifiConfigurato() { return g_imp.ssid[0] != 0; }
