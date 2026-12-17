#include "Ota.h"

#include <HTTPUpdate.h>
#include <NetworkClientSecure.h>
#include "AppConfig.h"
#include "Clients.h"
#include "Notify.h"
#include "esp_ota_ops.h"

static volatile bool s_richiesta = false;
static char          s_stato[80] = "Not checked yet";
static portMUX_TYPE  s_mux = portMUX_INITIALIZER_UNLOCKED;

static constexpr uint32_t PRIMO_CONTROLLO_MS = 120000;          /* 2 min after boot */
static constexpr uint32_t INTERVALLO_MS      = 24UL * 3600000UL; /* then once a day */
static constexpr uint32_t CONFERMA_MS        = 60000;            /* a new version is good after 1 min */

void otaControllaOra() { s_richiesta = true; }

void otaStato(char *out, size_t n)
{
    portENTER_CRITICAL(&s_mux);
    snprintf(out, n, "%s", s_stato);
    portEXIT_CRITICAL(&s_mux);
}

static void stato(const char *fmt, ...)
{
    char buf[80];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    portENTER_CRITICAL(&s_mux);
    memcpy(s_stato, buf, sizeof(buf));
    portEXIT_CRITICAL(&s_mux);
    Serial.printf("[OTA] %s\n", buf);
}

/* "1.2.3" -> 10203 */
static long numeroVersione(const char *v)
{
    while (*v == 'v' || *v == 'V' || *v == ' ') ++v;
    const long a = atol(v);
    const char *p = strchr(v, '.');
    const long b = p ? atol(p + 1) : 0;
    const char *q = p ? strchr(p + 1, '.') : nullptr;
    const long c = q ? atol(q + 1) : 0;
    return a * 10000 + b * 100 + c;
}

static void controlla()
{
    stato("Checking GitHub for updates...");
    String body;
    const int code = httpGet(OTA_VERSION_URL, body);
    if (code != 200) {
        stato(code == 404 ? "No release on GitHub yet (v" FW_VERSION ")" : "Couldn't reach GitHub (%d)", code);
        return;
    }
    body.trim();
    if (body.length() == 0 || body.length() > 16) { stato("Unreadable version.txt"); return; }
    if (numeroVersione(body.c_str()) <= numeroVersione(FW_VERSION)) {
        stato("Up to date (v" FW_VERSION ")");
        return;
    }
    if (f1LiveSessioneAttiva()) {
        stato("v%s available: installing after the live session", body.c_str());
        return;
    }

    stato("Installing v%s...", body.c_str());
    notifica(NOT_INFO, SND_COUNT, "Updating to v%s - the screen will restart in a minute or two", body.c_str());
    vTaskDelay(pdMS_TO_TICKS(1500));

    if (!reteLock(120000)) { stato("Network busy, will retry"); return; }
    NetworkClientSecure tls;
    tls.setInsecure();
    httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    httpUpdate.rebootOnUpdate(true);
    const t_httpUpdate_return r = httpUpdate.update(tls, OTA_BIN_URL);
    reteUnlock();
    if (r == HTTP_UPDATE_FAILED) {
        stato("Update failed: %s", httpUpdate.getLastErrorString().c_str());
        notifica(NOT_INFO, SND_COUNT, "Update failed, still on v" FW_VERSION);
    } else if (r == HTTP_UPDATE_NO_UPDATES) {
        stato("Up to date (v" FW_VERSION ")");
    }
    /* HTTP_UPDATE_OK: the board restarts by itself */
}

void otaTask(void *arg)
{
    (void)arg;
    const uint32_t avvio = millis();
    bool confermata = false;
    uint32_t prossimo = PRIMO_CONTROLLO_MS;
    bool     fatto = false;          /* checked at least once */
    uint32_t ultimo = 0;
    while (true) {
        /* rollback protection: mark this version good once it has run a minute */
        if (!confermata && millis() - avvio >= CONFERMA_MS) {
            const esp_partition_t *p = esp_ota_get_running_partition();
            esp_ota_img_states_t st;
            if (p != nullptr && esp_ota_get_state_partition(p, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
                esp_ota_mark_app_valid_cancel_rollback();
                Serial.println("[OTA] new version confirmed");
            }
            confermata = true;
        }
        const bool ora = s_richiesta || (millis() - avvio >= prossimo && (!fatto || millis() - ultimo >= INTERVALLO_MS));
        if (ora && reteOk()) {
            s_richiesta = false;
            fatto = true;
            prossimo = 0;
            controlla();
            ultimo = millis();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
