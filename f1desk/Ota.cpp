#include "Ota.h"

#include <HTTPUpdate.h>
#include <NetworkClientSecure.h>
#include "AppConfig.h"
#include "BoardLvgl.h"
#include "Clients.h"
#include "Ui.h"
#include "Notify.h"
#include "esp_ota_ops.h"

static volatile bool s_richiesta = false;
static char          s_stato[80] = "Not checked yet";
static portMUX_TYPE  s_mux = portMUX_INITIALIZER_UNLOCKED;
static bool s_rinvioLive = false;   /* the last check put the install off for a live session */

static constexpr uint32_t PRIMO_CONTROLLO_MS = 120000;          /* 2 min after boot */
static constexpr uint32_t INTERVALLO_MS      = 24UL * 3600000UL; /* then once a day */
static constexpr uint32_t RIPROVA_MS         = 15UL * 60000UL;   /* sooner when an install was put off */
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

static lv_obj_t *s_avviso = nullptr;    /* the update notice, while it is on screen */

/* full-screen notice while installing: writing flash makes the screen glitch,
 * so say clearly what is happening and not to unplug */
static void avvisoAggiornamento(const char *versione)
{
    if (!lvglLock(2000)) return;
    if (s_avviso != nullptr) lv_obj_delete(s_avviso);   /* one left over from a failed removal */
    lv_obj_t *p = lv_obj_create(lv_layer_top());
    s_avviso = p;
    lv_obj_set_size(p, UI_W, UI_H);
    lv_obj_set_style_bg_color(p, C_BG, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(p, 0, 0);
    lv_obj_set_style_radius(p, 0, 0);
    lv_obj_t *l = lv_label_create(p);
    lv_label_set_text_fmt(l, LV_SYMBOL_DOWNLOAD "  Updating to v%s\n\nDon't unplug the display.\n"
                             "It restarts by itself in a minute or two.", versione);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(l, C_TEXT, 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(l);
    lvglUnlock();
    vTaskDelay(pdMS_TO_TICKS(500));      /* let it be drawn before flash writes start */
}

/* take the notice down again when the install ends without a restart */
static void togliAvviso()
{
    if (s_avviso == nullptr || !lvglLock(2000)) return;
    lv_obj_delete(s_avviso);
    s_avviso = nullptr;
    lvglUnlock();
}

/* returns true when a newer version was found but the install was put off */
static bool controlla()
{
    s_rinvioLive = false;
    stato("Checking GitHub for updates...");
    String body;
    const int code = httpGet(OTA_VERSION_URL, body);
    if (code != 200) {
        stato(code == 404 ? "No release on GitHub yet (v" FW_VERSION ")" : "Couldn't reach GitHub (%d)", code);
        return false;
    }
    body.trim();
    if (body.length() == 0 || body.length() > 16) { stato("Unreadable version.txt"); return false; }
    if (numeroVersione(body.c_str()) <= numeroVersione(FW_VERSION)) {
        stato("Up to date (v" FW_VERSION ")");
        return false;
    }
    if (f1LiveSessioneAttiva()) {
        stato("v%s available: installing after the live session", body.c_str());
        s_rinvioLive = true;
        return true;
    }

    stato("Installing v%s...", body.c_str());
    if (!reteLock(120000)) { stato("Network busy, will retry"); return true; }
    avvisoAggiornamento(body.c_str());

    NetworkClientSecure tls;
    tls.setInsecure();
    httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    httpUpdate.rebootOnUpdate(true);
    /* the download loop inside httpUpdate never yields on a slow link: take
     * core 0's idle task off the watchdog for the length of the update */
    disableCore0WDT();
    const t_httpUpdate_return r = httpUpdate.update(tls, OTA_BIN_URL);
    enableCore0WDT();
    reteUnlock();
    if (r == HTTP_UPDATE_FAILED) {
        stato("Update failed: %s", httpUpdate.getLastErrorString().c_str());
        notifica(NOT_INFO, SND_COUNT, "Update failed, still on v" FW_VERSION);
        ESP.restart();                   /* clears the notice and starts clean */
    } else if (r == HTTP_UPDATE_NO_UPDATES) {
        stato("Up to date (v" FW_VERSION ")");
    }
    /* HTTP_UPDATE_OK: the board restarts by itself */
    togliAvviso();
    return false;
}

void otaTask(void *arg)
{
    (void)arg;
    const uint32_t avvio = millis();
    bool confermata = false;
    uint32_t prossimo = PRIMO_CONTROLLO_MS;
    bool     fatto = false;          /* checked at least once */
    uint32_t ultimo = 0;
    uint32_t attesa = INTERVALLO_MS; /* until the next periodic check */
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
        const bool manuale = s_richiesta;
        const bool ora = manuale || (millis() - avvio >= prossimo && (!fatto || millis() - ultimo >= attesa));
        if (ora && reteOk()) {
            fatto = true;
            prossimo = 0;
            if (!manuale && s_rinvioLive && f1LiveSessioneAttiva()) {
                /* s_richiesta is left alone here: a press that lands after
                 * 'manuale' was read stays pending for the next pass */
                attesa = RIPROVA_MS;            /* still live: the update waits, no need to ask GitHub again */
            } else {
                s_richiesta = false;
                attesa = controlla() ? RIPROVA_MS : INTERVALLO_MS;
            }
            ultimo = millis();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
