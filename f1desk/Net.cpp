/* ============================================================================
 *  Net - shared HTTPS GET and the network lock
 *  (moved out of the original FootballClient.cpp, which was removed)
 * ========================================================================== */
#include <HTTPClient.h>
#include <WiFi.h>

#include "AppConfig.h"
#include "Clients.h"
#include "DataModel.h"
#include "esp_heap_caps.h"


/* ---------------------------------------------------------------------------
 *  HTTP (also shared with the F1 client)
 * ------------------------------------------------------------------------- */
/* The body is read by hand instead of using getString(): getString() waits for
 * data in a loop without ever yielding the CPU and, with a slow reply, it
 * triggers the core 0 watchdog (verified with addr2line on 04/10/2026). */
static bool leggiRigaHttp(NetworkClient &s, char *buf, size_t n)
{
    if (n == 0) return false;
    size_t i = 0;
    uint32_t t0 = millis();
    while (millis() - t0 < WEB_HTTP_TIMEOUT_MS) {
        if (s.available() > 0) {
            const int c = s.read();
            if (c < 0) continue;
            t0 = millis();
            if (c == '\n') {
                if (i > 0 && buf[i - 1] == '\r') --i;
                buf[i] = 0;
                return true;
            }
            if (i + 1 < n) buf[i++] = (char)c;
        } else if (!s.connected()) {
            buf[i] = 0;
            return i > 0;
        } else {
            vTaskDelay(pdMS_TO_TICKS(2));
        }
    }
    buf[i] = 0;
    return false;
}

static bool leggiBlocco(NetworkClient &s, String &out, long quanti)
{
    uint8_t buf[1024];
    uint32_t t0 = millis();
    long letti = 0;
    while (quanti < 0 || letti < quanti) {
        const int disp = s.available();
        if (disp > 0) {
            size_t vuoi = sizeof(buf);
            if (quanti >= 0 && (long)vuoi > quanti - letti) vuoi = (size_t)(quanti - letti);
            const int r = s.read(buf, vuoi);
            if (r > 0) {
                out.concat(reinterpret_cast<const char *>(buf), (unsigned int)r);
                letti += r;
                t0 = millis();
                continue;
            }
        } else if (!s.connected()) {
            return quanti < 0;           /* no length: end = connection closed */
        }
        if (millis() - t0 > WEB_HTTP_TIMEOUT_MS) return false;
        vTaskDelay(pdMS_TO_TICKS(2));
    }
    return true;
}

/* Only one HTTPS connection at a time: every TLS handshake takes a lot of
 * internal RAM, which on the ESP32-S3 is shared with the WiFi stack. */
static SemaphoreHandle_t s_reteMutex = nullptr;

/* called once from setup(), before any task starts: creating the mutex lazily
 * would let two tasks each create (and hold) a different one */
void reteInit()
{
    if (s_reteMutex == nullptr) s_reteMutex = xSemaphoreCreateMutex();
}

bool reteLock(uint32_t timeoutMs)
{
    if (s_reteMutex == nullptr) return false;
    return xSemaphoreTake(s_reteMutex, pdMS_TO_TICKS(timeoutMs)) == pdTRUE;
}

void reteUnlock()
{
    if (s_reteMutex != nullptr) xSemaphoreGive(s_reteMutex);
}

static int httpGetInterno(const String &url, String &out, bool gzip);

int httpGet(const String &url, String &out, bool gzip)
{
    if (!reteLock(60000)) return -20;
    const int code = httpGetInterno(url, out, gzip);
    reteUnlock();
    if (code != HTTP_CODE_OK) {
        Serial.printf("[HTTP] %d  %s  (free internal RAM %u)\n", code, url.c_str(),
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    }
    return code;
}

static int httpGetInterno(const String &url, String &out, bool gzip)
{
    out = "";
    HTTPClient http;
    http.setTimeout(WEB_HTTP_TIMEOUT_MS);
    http.setConnectTimeout(WEB_HTTP_TIMEOUT_MS);
    http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
    http.setReuse(false);
    http.setUserAgent("f1desk/" FW_VERSION " (ESP32-S3)");
    if (gzip) http.setAcceptEncoding("gzip");
    const char *chiavi[] = { "Transfer-Encoding" };
    http.collectHeaders(chiavi, 1);
    if (!http.begin(url)) return -1;
    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        http.end();
        return code;
    }

    NetworkClient *s = http.getStreamPtr();
    if (s == nullptr) { http.end(); return -2; }
    const bool chunked = http.header("Transfer-Encoding").equalsIgnoreCase("chunked");
    const int size = http.getSize();
    bool ok = true;
    if (chunked) {
        out.reserve(32768);
        char riga[32];
        while (true) {
            if (!leggiRigaHttp(*s, riga, sizeof(riga))) { ok = false; break; }
            const long n = strtol(riga, nullptr, 16);
            if (n <= 0) break;
            if (!leggiBlocco(*s, out, n)) { ok = false; break; }
            leggiRigaHttp(*s, riga, sizeof(riga));     /* CRLF after the block */
        }
    } else {
        if (size > 0) out.reserve(size + 1);
        ok = leggiBlocco(*s, out, size);
    }
    http.end();
    if (!ok) {
        out = "";
        return -12;
    }
    return code;
}

bool reteOk()
{
    return WiFi.status() == WL_CONNECTED && orologioValido();
}
