// SPDX-License-Identifier: GPL-3.0-or-later
#include "web.h"
#include "printer.h"
#include "canvas.h"
#include "_index_html.h"   // auto-generated from web/index.html
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiManager.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <mbedtls/base64.h>

namespace web {

namespace {

// ── Limits ──────────────────────────────────────────────────────────────
constexpr uint16_t MAX_WIDTH = 384;                    // head width
constexpr uint16_t MAX_ROWS = 1000;                    // ~48 KB raster cap
constexpr size_t RASTER_BUF = (size_t)(MAX_WIDTH / 8) * MAX_ROWS;

// ── Print job queue (single slot) ───────────────────────────────────────
uint8_t s_raster[RASTER_BUF];
volatile uint16_t s_jobW = 0, s_jobH = 0;
volatile uint8_t s_jobDensity = 1;
volatile bool s_pending = false;
volatile bool s_active = false;
volatile bool s_lastOk = true;
char s_lastError[64] = "";
uint32_t s_pendingSince = 0;
portMUX_TYPE s_jobMux = portMUX_INITIALIZER_UNLOCKED;

// ── HTTP server, runs in its own task on core 0 ─────────────────────────
WebServer s_server(80);
volatile bool s_rejoin = false;         // (re)join stored credentials requested
volatile bool s_portalActive = false;   // WiFiManager config portal running
volatile uint32_t s_resetAt = 0;        // millis() of pending ESP.restart()
bool s_mdnsUp = false;
String s_theme = "classic";             // web UI theme: "classic" | "win"
uint32_t s_upOffset = 0;                // raster bytes streamed by upload cb
String s_apSsid = "ESP32-4777";
WiFiManager s_wm;                       // captive portal for initial setup

bool queueJob(const uint8_t *data, size_t len, uint16_t w, uint16_t h,
              uint8_t density, const char **err) {
    if (w % 8 || w == 0 || h == 0 || w > MAX_WIDTH || h > MAX_ROWS) {
        *err = "invalid size (width multiple of 8, max 384x1000)";
        return false;
    }
    if ((size_t)(w / 8) * h != len) {
        *err = "body size does not match width/height";
        return false;
    }
    portENTER_CRITICAL(&s_jobMux);
    if (s_pending || s_active) {
        portEXIT_CRITICAL(&s_jobMux);
        *err = "printer busy";
        return false;
    }
    memcpy((void *)s_raster, data, len);  // data may alias s_raster: no-op
    s_jobW = w;
    s_jobH = h;
    s_jobDensity = density > 2 ? 1 : density;
    s_pending = true;
    s_pendingSince = millis();
    portEXIT_CRITICAL(&s_jobMux);
    return true;
}

// ── Status JSON (aggregates printer + job state) ────────────────────────
String statusJson() {
    prn::Status st = prn::getStatus();
    bool conn = prn::ready();
    portENTER_CRITICAL(&s_jobMux);
    bool pending = s_pending;
    bool active = s_active;
    bool lastOk = s_lastOk;
    portEXIT_CRITICAL(&s_jobMux);

    String s = "{";
    s += "\"connected\":" + String(conn ? "true" : "false");
    s += ",\"model\":\"" + String(st.model) + "\"";
    s += ",\"firmware\":\"" + String(st.firmware) + "\"";
    s += ",\"serial\":\"" + String(st.serial) + "\"";
    s += ",\"battery\":" + String(st.battery);
    s += ",\"paper\":" + String(st.paper ? "true" : "false");
    s += ",\"statusValid\":" + String(st.valid ? "true" : "false");
    s += ",\"printing\":" + String(prn::printActive() ? "true" : "false");
    s += ",\"sent\":" + String((unsigned long)prn::printSent());
    s += ",\"total\":" + String((unsigned long)prn::printTotal());
    s += ",\"jobPending\":" + String(pending ? "true" : "false");
    s += ",\"autofeed\":" + String((unsigned)prn::autoFeedDots());
    s += ",\"theme\":\"" + s_theme + "\"";
    s += ",\"lastOk\":" + String(lastOk ? "true" : "false");
    s += ",\"error\":\"" + String(prn::lastPrintError()) + "\"";
    s += ",\"ap\":\"" + s_apSsid + "\"";
    s += ",\"portal\":" + String(s_portalActive ? "true" : "false");
    s += ",\"ip\":\"" + (WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                                       : WiFi.softAPIP().toString()) + "\"";
    s += "}";
    return s;
}

// ── Server-side text rendering (5x7 font) for /api/print/text ───────────
bool renderServerText(const String &text, int scale, uint8_t density,
                      const char **err) {
    if (!text.length()) { *err = "empty text"; return false; }
    if (scale < 1) scale = 1;
    if (scale > 5) scale = 5;

    const int charsPerLine = MAX_WIDTH / (6 * scale);
    int lines = 1, cur = 0;
    for (const char *p = text.c_str(); *p;) {
        uint16_t cp = nextCodepoint(p);
        if (cp == '\n' || cur == charsPerLine) { lines++; cur = 0; }
        else cur++;
    }
    const int lineH = 8 * scale;
    if ((size_t)lines * lineH + 8 > (size_t)MAX_ROWS) {
        *err = "text too long";
        return false;
    }
    Canvas c(MAX_WIDTH, lines * lineH + 8);
    if (!c.ok()) { *err = "out of memory"; return false; }

    int x = 4, y = 4;
    const char *base = text.c_str();
    for (const char *p = base; *p;) {
        const char *start = p;
        uint16_t cp = nextCodepoint(p);
        if (cp == '\n' || x + 6 * scale > MAX_WIDTH - 4) {
            x = 4;
            y += lineH;
            if (cp == '\n') continue;
        }
        c.drawText(text.substring(start - base, p - base).c_str(), x, y, scale);
        x += 6 * scale;
    }
    return queueJob(c.data(), c.byteLen(), c.width(), c.height(), density, err);
}

// Minimal extraction of "text" and "scale" from a JSON body.
String jsonGet(const String &body, const char *key) {
    String pat = "\"" + String(key) + "\"";
    int k = body.indexOf(pat);
    if (k < 0) return "";
    k = body.indexOf(':', k + pat.length());
    if (k < 0) return "";
    k++;
    while (k < (int)body.length() && isspace(body[k])) k++;
    if (k >= (int)body.length()) return "";
    if (body[k] == '"') {  // string value with minimal escapes
        String out;
        k++;
        while (k < (int)body.length() && body[k] != '"') {
            if (body[k] == '\\' && k + 1 < (int)body.length()) {
                k++;
                char c = body[k];
                if (c == 'n') out += '\n';
                else if (c == 't') out += '\t';
                else out += c;
            } else out += body[k];
            k++;
        }
        return out;
    }
    int e = k;
    while (e < (int)body.length() && body[e] != ',' && body[e] != '}') e++;
    return body.substring(k, e);
}

// ── HTTP handlers ───────────────────────────────────────────────────────
void handleIndex() {
    // Never cache the frontend: an old cached page (e.g. sending raw binary
    // rasters) can silently mismatch a newer firmware's API.
    s_server.sendHeader("Cache-Control", "no-store", true);
    s_server.send_P(200, "text/html", reinterpret_cast<const char *>(INDEX_HTML));
}

// Streaming raster upload: called by the WebServer while parsing a
// multipart/form-data body, in 1436-byte chunks — no large Strings, so the
// body size is only limited by the 48 KB job buffer.
void handleImageUpload() {
    HTTPUpload &up = s_server.upload();
    switch (up.status) {
        case UPLOAD_FILE_START:
            s_upOffset = 0;
            break;
        case UPLOAD_FILE_WRITE:
            if (s_upOffset + up.currentSize <= RASTER_BUF) {
                memcpy(s_raster + s_upOffset, up.buf, up.currentSize);
                s_upOffset += up.currentSize;
            } else {
                s_upOffset = RASTER_BUF + 1;  // overflow → validation fails
            }
            break;
        case UPLOAD_FILE_ABORTED:
            s_upOffset = 0;
            break;
        default:
            break;
    }
}

void handleStatus() { s_server.send(200, "application/json", statusJson()); }

void handlePrintText() {
    String text, json;
    uint8_t density = 1;
    int scale = 3;

    if (s_server.hasArg("text")) {
        text = s_server.arg("text");
        if (s_server.hasArg("scale")) scale = s_server.arg("scale").toInt();
        if (s_server.hasArg("density")) density = s_server.arg("density").toInt();
    } else {
        json = s_server.arg("plain");
        text = jsonGet(json, "text");
        String v = jsonGet(json, "scale");
        if (v.length()) scale = v.toInt();
        v = jsonGet(json, "density");
        if (v.length()) density = v.toInt();
    }

    if (!text.length()) {
        s_server.send(400, "application/json",
                      "{\"error\":\"no text found (send as form field "
                      "'text=...', or as JSON body with header "
                      "'Content-Type: application/json')\"}");
        return;
    }

    const char *err = nullptr;
    if (renderServerText(text, scale, density, &err))
        s_server.send(202, "application/json", "{\"queued\":true}");
    else
        s_server.send(400, "application/json",
                      String("{\"error\":\"") + (err ? err : "bad request") +
                          "\"}");
}

void handlePrintImage() {
    // Primary transport: multipart/form-data with a file part named "raster"
    // containing the raw packed bitmap (streamed into s_raster by
    // handleImageUpload). Fallback for scripting: a plain text body holding
    // base64 of the bitmap (binary bodies get truncated by the WebServer's
    // NUL-terminated String handling).
    uint16_t w = s_server.header("X-Width").toInt();
    uint16_t h = s_server.header("X-Height").toInt();
    uint8_t density = s_server.header("X-Density").toInt();

    if (w % 8 || w == 0 || h == 0 || w > MAX_WIDTH || h > MAX_ROWS) {
        s_server.send(400, "application/json",
                      "{\"error\":\"invalid size (width multiple of 8, "
                      "max 384x1000)\"}");
        return;
    }

    size_t expected = (size_t)(w / 8) * h;
    size_t got = s_upOffset;

    if (!got) {  // no streamed upload → try the base64 fallback
        String b64 = s_server.arg("plain");
        // strip whitespace in place (browser sends clean base64 anyway)
        size_t n = 0;
        for (size_t i = 0; i < b64.length(); ++i)
            if (!isspace((int)b64[i])) b64[n++] = b64[i];
        b64.remove((unsigned int)n);
        if (!b64.length()) {
            Serial.printf("[NET] image: empty body (%u bytes received raw)\n",
                          (unsigned)b64.length());
            s_server.send(400, "application/json",
                          "{\"error\":\"empty body (send multipart file "
                          "'raster', or base64 in a text body)\"}");
            return;
        }
        size_t olen = 0;
        int rc = mbedtls_base64_decode((uint8_t *)s_raster, RASTER_BUF, &olen,
                                       (const uint8_t *)b64.c_str(),
                                       b64.length());
        if (rc != 0 || olen != expected) {
            Serial.printf("[NET] image: decode rc=%d, got %u of %u bytes "
                          "(b64 len %u, %ux%u)\n",
                          rc, (unsigned)olen, (unsigned)expected,
                          (unsigned)b64.length(), w, h);
            s_server.send(400, "application/json",
                          String("{\"error\":\"body size does not match "
                                 "width/height (got ") +
                              (rc == 0 ? (unsigned)olen : 0) + " of " +
                              (unsigned)expected + " bytes}\"}");
            return;
        }
        got = olen;
    }

    if (got != expected) {
        Serial.printf("[NET] image: got %u of %u bytes (%ux%u)\n",
                      (unsigned)got, (unsigned)expected, w, h);
        s_server.send(400, "application/json",
                      String("{\"error\":\"body size does not match "
                             "width/height (got ") +
                          (unsigned)got + " of " + (unsigned)expected +
                          " bytes}\"}");
        s_upOffset = 0;
        return;
    }

    const char *err = nullptr;
    if (queueJob(s_raster, expected, w, h, density, &err)) {
        s_upOffset = 0;
        String ok = "{\"queued\":true,\"width\":" + String(w) +
                    ",\"height\":" + String(h) + "}";
        s_server.send(202, "application/json", ok);
    } else {
        s_upOffset = 0;
        s_server.send(400, "application/json",
                      String("{\"error\":\"") + (err ? err : "bad request") +
                          "\"}");
    }
}

void handleWifi() {
    String ssid = s_server.hasArg("ssid") ? s_server.arg("ssid")
                                          : jsonGet(s_server.arg("plain"), "ssid");
    String pass = s_server.hasArg("pass") ? s_server.arg("pass")
                                          : jsonGet(s_server.arg("plain"), "pass");
    if (!ssid.length()) {
        s_server.send(400, "application/json", "{\"error\":\"ssid missing\"}");
        return;
    }
    Preferences prefs;
    prefs.begin("prn4777", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();
    s_rejoin = true;  // consumed by the server task (stops portal, joins)
    s_server.send(200, "application/json",
                  "{\"ok\":true,\"msg\":\"joining " + ssid + "\"}");
}

void handleFactoryReset() {
    // Wipe all persisted state: our credentials/settings namespace,
    // WiFiManager's stored WiFi, and the SDK's last-association cache.
    Preferences prefs;
    prefs.begin("prn4777", false);
    prefs.clear();
    prefs.end();
    s_wm.resetSettings();
    WiFi.persistent(true);
    WiFi.disconnect(true, true);
    Serial.println("[NET] factory reset — restarting into the setup portal");
    s_resetAt = millis() + 1500;  // let the response flush before restarting
    s_server.send(200, "application/json",
                  "{\"ok\":true,\"msg\":\"factory reset, restarting into "
                  "the setup portal\"}");
}

void handleSettings() {
    String af = s_server.hasArg("autofeed")
                    ? s_server.arg("autofeed")
                    : jsonGet(s_server.arg("plain"), "autofeed");
    if (af.length()) {
        long v = af.toInt();
        if (v < 0 || v > 255) {
            s_server.send(400, "application/json",
                          "{\"error\":\"autofeed must be 0..255\"}");
            return;
        }
        prn::setAutoFeed((uint16_t)v);
    }
    String th = s_server.hasArg("theme") ? s_server.arg("theme")
                                         : jsonGet(s_server.arg("plain"), "theme");
    if (th.length()) {
        if (th != "classic" && th != "win95" && th != "win1" &&
            th != "matrix") {
            s_server.send(400, "application/json",
                          "{\"error\":\"theme must be 'classic', 'win95', "
                          "'win1' or 'matrix'\"}");
            return;
        }
        s_theme = th;
        Preferences prefs;
        prefs.begin("prn4777", false);
        prefs.putString("theme", th);
        prefs.end();
    }
    s_server.send(200, "application/json",
                  "{\"ok\":true,\"autofeed\":" +
                      String((unsigned)prn::autoFeedDots()) +
                      ",\"theme\":\"" + s_theme + "\"}");
}

// ── WiFi connection management ──────────────────────────────────────────
// Runs in the web server task: WiFiManager's portal server and our API
// server both use port 80, so our server is stopped while the portal is
// open and re-bound when it closes. All portal calls happen in one task.

void startMdns() {
    if (s_mdnsUp) return;
    if (MDNS.begin("craftsco4777")) {
        s_mdnsUp = true;
        Serial.println("[NET] mDNS: http://craftsco4777.local");
    }
}

// Blocking join from the credentials stored under /api/wifi or the serial
// 'wifi' command. Returns false if nothing is stored or the join failed.
bool directJoin() {
    Preferences prefs;
    prefs.begin("prn4777", true);
    String ssid = prefs.getString("ssid", "");
    String pass = prefs.getString("pass", "");
    prefs.end();
    if (!ssid.length()) return false;

    Serial.printf("[NET] joining '%s'...\n", ssid.c_str());
    WiFi.mode(WIFI_AP_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 12000)
        delay(200);
    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[NET] connected, IP %s\n",
                      WiFi.localIP().toString().c_str());
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        startMdns();
        return true;
    }
    Serial.println("[NET] join failed");
    return false;
}

// Non-blocking captive portal (tzapu/WiFiManager). autoConnect() first tries
// whatever credentials it has stored itself; if none work it opens the
// portal AP and returns immediately — s_wm.process() must then be polled.
void startPortal() {
    Serial.println("[NET] no working WiFi — starting config portal");
    s_server.stop();  // free port 80 for the portal's captive server
    s_mdnsUp = false;
    s_wm.setConnectTimeout(10);           // s, for its own stored creds
    s_wm.setConfigPortalTimeout(0);       // portal stays open until used
    s_wm.setConfigPortalBlocking(false);  // keep the server task alive
    s_wm.setBreakAfterConfig(true);
    s_wm.setTitle("Crafts&Co 4777 printer");
    s_wm.setSaveConfigCallback([] {
        Serial.println("[NET] portal: credentials saved, connecting...");
    });
    s_wm.setAPCallback([](WiFiManager *m) {
        Serial.printf("[NET] portal AP '%s' at http://%s\n",
                      m->getConfigPortalSSID().c_str(),
                      WiFi.softAPIP().toString().c_str());
    });
    bool connected = s_wm.autoConnect(s_apSsid.c_str());
    if (connected) {
        Serial.printf("[NET] connected, IP %s\n",
                      WiFi.localIP().toString().c_str());
        startMdns();
        s_server.begin();  // portal never opened — rebind our server
    } else {
        s_portalActive = true;
    }
}

// Close the portal, if one is running, and re-bind our HTTP server.
void stopPortal() {
    if (!s_portalActive) return;
    s_wm.stopConfigPortal();
    s_portalActive = false;
    s_server.begin();
    Serial.println("[NET] config portal closed");
}

void serverTask(void *) {
    for (;;) {
        // (re)join request from POST /api/wifi or the serial 'wifi' command
        if (s_rejoin) {
            s_rejoin = false;
            stopPortal();
            if (!directJoin()) startPortal();  // failed → back to the portal
        }

        // drive the captive portal while it is open
        if (s_portalActive) {
            s_wm.process();
            if (!s_wm.getConfigPortalActive()) {
                // portal finished: saved credentials connected successfully,
                // or it was closed via its "exit" page
                s_portalActive = false;
                s_server.begin();  // take port 80 back
                if (WiFi.status() == WL_CONNECTED) {
                    Serial.printf("[NET] connected, IP %s\n",
                                  WiFi.localIP().toString().c_str());
                    startMdns();
                } else {
                    Serial.println("[NET] portal closed without connection");
                }
            }
        }

        s_server.handleClient();
        if (s_resetAt && (int32_t)(millis() - s_resetAt) >= 0)
            ESP.restart();  // factory reset: wipe done, response was sent
        vTaskDelay(pdMS_TO_TICKS(2));
    }
}

}  // namespace


namespace {

void beginServer() {
    const char *headers[] = {"X-Width", "X-Height", "X-Density"};
    s_server.collectHeaders(headers, 3);
    s_server.on("/", HTTP_GET, handleIndex);
    s_server.on("/api/status", HTTP_GET, handleStatus);
    s_server.on("/api/print/text", HTTP_POST, handlePrintText);
    s_server.on("/api/print/image", HTTP_POST, handlePrintImage,
                handleImageUpload);
    s_server.on("/api/wifi", HTTP_POST, handleWifi);
    s_server.on("/api/settings", HTTP_POST, handleSettings);
    s_server.on("/api/factory-reset", HTTP_POST, handleFactoryReset);
    if (!s_portalActive) s_server.begin();  // else: portal owns port 80 for now
    xTaskCreatePinnedToCore(serverTask, "webserver", 8192, nullptr,
                            1, nullptr, 0);
}

}  // namespace

String url() {
    if (WiFi.status() == WL_CONNECTED)
        return "http://" + WiFi.localIP().toString() + " (http://craftsco4777.local)";
    if (s_portalActive)
        return "config portal: join AP '" + s_apSsid + "' (http://" +
               WiFi.softAPIP().toString() + ")";
    return "no network";
}

void connectSta(const String &ssid, const String &pass) {
    Preferences prefs;
    prefs.begin("prn4777", false);
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    prefs.end();
    s_rejoin = true;  // consumed by the server task (stops portal, joins)
}

void begin() {
    {   // persisted web UI theme
        Preferences prefs;
        prefs.begin("prn4777", true);
        String th = prefs.getString("theme", "classic");
        prefs.end();
        if (th == "win") th = "win95";  // migrate pre-rename value
        if (th == "win95" || th == "win1") s_theme = th;
    }
    if (!directJoin()) startPortal();
    beginServer();  // binds our server only if the portal is not open
}

const uint8_t *takeJob(uint16_t &width, uint16_t &height, uint8_t &density) {
    portENTER_CRITICAL(&s_jobMux);
    if (!s_pending) {
        portEXIT_CRITICAL(&s_jobMux);
        return nullptr;
    }
    s_pending = false;
    s_active = true;
    width = s_jobW;
    height = s_jobH;
    density = s_jobDensity;
    portEXIT_CRITICAL(&s_jobMux);
    return s_raster;
}

void jobDone(bool ok, const char *error) {
    portENTER_CRITICAL(&s_jobMux);
    s_active = false;
    s_lastOk = ok;
    portEXIT_CRITICAL(&s_jobMux);
    strlcpy(s_lastError, error ? error : "", sizeof(s_lastError));
}

bool jobPending() {
    portENTER_CRITICAL(&s_jobMux);
    bool p = s_pending;
    portEXIT_CRITICAL(&s_jobMux);
    return p;
}

uint32_t jobPendingSince() { return s_pendingSince; }

}  // namespace web
