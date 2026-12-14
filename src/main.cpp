// SPDX-License-Identifier: GPL-3.0-or-later
#include <Arduino.h>
#include "printer.h"
#include "canvas.h"
#include "web.h"

// ── Configuration ──────────────────────────────────────────────────────
//
// Crafts&Co 4777 print driver. After flashing, open the serial monitor at
// 115200 baud and type `help`. The firmware keeps a BLE connection to the
// printer alive and prints whatever you command:
//
//   help              list commands
//   info              model / firmware / serial / battery / paper status
//   test              print built-in test pattern
//   text Hello World  print text (5x7 font, 3x scale)
//   feed 80           feed paper by n dots
//   density 0|1|2     print darkness
//   autofeed <dots>   paper fed automatically after each print
//   img 384 300       print a raw 1-bit bitmap; follow with
//                     (384/8)*300 = 14400 bytes as hex digits
//   cmd 10 FF 40      send arbitrary bytes to the printer (FF02)
//   wifi <ssid> <pw>  join a WiFi network (enables the web frontend)
//   ip                show the web frontend URL
//
// The BOOT button (GPIO0) prints the test pattern without a PC.
// The web frontend runs at http://craftsco4777.local (or the IP from `ip`).

#define PRINT_WIDTH 384     // printer head width in pixels
#define WIDTH_BYTES (PRINT_WIDTH / 8)

// ── Test pattern ───────────────────────────────────────────────────────
static void printTestPattern() {
    const int H = 320;
    Canvas c(PRINT_WIDTH, H);
    if (!c.ok()) { Serial.println("out of memory"); return; }

    // Border
    for (int y = 0; y < H; ++y) {
        c.setPixel(0, y); c.setPixel(1, y);
        c.setPixel(PRINT_WIDTH - 2, y); c.setPixel(PRINT_WIDTH - 1, y);
    }
    for (int x = 0; x < PRINT_WIDTH; ++x) {
        c.setPixel(x, 0); c.setPixel(x, 1);
        c.setPixel(x, H - 2); c.setPixel(x, H - 1);
    }

    // Headline
    c.drawText("CRAFTSCO 4777", 24, 12, 3);

    int y = 50;
    // Horizontal stripes (checks row registration)
    for (int yy = 0; yy < 12; ++yy)
        if (yy < 6)
            for (int x = 8; x < PRINT_WIDTH - 8; ++x) c.setPixel(x, y + yy);
    y += 16;

    // Vertical stripes (checks column registration)
    for (int x = 8; x < PRINT_WIDTH - 8; ++x)
        if ((x / 4) % 2 == 0)
            for (int yy = 0; yy < 12; ++yy) c.setPixel(x, y + yy);
    y += 16;

    // Checkerboard
    for (int yy = 0; yy < 24; ++yy)
        for (int x = 8; x < PRINT_WIDTH - 8; ++x)
            if (((x / 4) + (yy / 4)) % 2 == 0) c.setPixel(x, y + yy);
    y += 28;

    // Dithered horizontal gradient (4x4 Bayer) - heat / contrast check
    static const uint8_t bayer[4][4] = {
        {0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    for (int yy = 0; yy < 24; ++yy)
        for (int x = 8; x < PRINT_WIDTH - 8; ++x) {
            int level = (x - 8) * 255 / (PRINT_WIDTH - 17);  // 0..255
            if (level < bayer[yy % 4][x % 4] * 16 + 8) c.setPixel(x, y + yy);
        }
    y += 28;

    // Diagonals
    for (int x = 8; x < PRINT_WIDTH - 8; ++x)
        for (int k = 0; k < 16; ++k) c.setPixel(x, y + ((x + k) % 16));
    y += 20;

    c.drawText("ESP32 print driver", 24, y, 2);
    c.drawText("test 0123456789", 24, y + 18, 2);

    prn::printBitmap(c.data(), c.byteLen(), c.width(), c.height());
}

// ── Text printing ──────────────────────────────────────────────────────
static void printText(const String &text) {
    const int scale = 3;                       // 15x21 px per char
    const int charsPerLine = PRINT_WIDTH / (6 * scale);
    int lines = 1, cur = 0;
    for (const char *p = text.c_str(); *p;) {  // crude wrap
        uint16_t cp = nextCodepoint(p);
        if (cp == '\n' || cur == charsPerLine) { lines++; cur = 0; }
        else cur++;
    }
    const int lineH = 8 * scale;
    Canvas c(PRINT_WIDTH, lines * lineH + 8);
    if (!c.ok()) { Serial.println("out of memory"); return; }

    int x = 4, y = 4;
    const char *base = text.c_str();
    for (const char *p = base; *p;) {
        const char *start = p;
        uint16_t cp = nextCodepoint(p);
        if (cp == '\n' || x + 6 * scale > PRINT_WIDTH - 4) {
            x = 4; y += lineH;
            if (cp == '\n') continue;
        }
        c.drawText(text.substring(start - base, p - base).c_str(), x, y, scale);
        x += 6 * scale;
    }
    prn::printBitmap(c.data(), c.byteLen(), c.width(), c.height());
}

// ── Raw bitmap upload: `img <W> <H>` then hex digits ───────────────────
static bool readHexBitmap(int w, int h, size_t expected) {
    uint8_t *buf = (uint8_t *)malloc(expected);
    if (!buf) { Serial.println("out of memory"); return false; }

    Serial.printf("send %u hex bytes now (timeout 60s)\n", (unsigned)expected);
    size_t got = 0;
    uint8_t cur = 0, nibbles = 0;
    uint32_t lastRx = millis();
    while (got < expected && millis() - lastRx < 60000) {
        while (Serial.available()) {
            char ch = (char)Serial.read();
            uint8_t v;
            if (ch >= '0' && ch <= '9') v = ch - '0';
            else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
            else if (ch >= 'A' && ch <= 'F') v = ch - 'A' + 10;
            else continue;  // ignore whitespace / separators
            cur = (cur << 4) | v;
            if (++nibbles == 2) {
                buf[got++] = cur;
                cur = 0; nibbles = 0;
                if (got % 1024 == 0) Serial.printf("  %u/%u\n",
                                                   (unsigned)got, (unsigned)expected);
            }
            lastRx = millis();
        }
        delay(2);
    }
    bool ok = (got == expected);
    if (!ok) {
        Serial.printf("timeout after %u/%u bytes\n", (unsigned)got,
                      (unsigned)expected);
    } else {
        prn::printBitmap(buf, expected, (uint16_t)w, (uint16_t)h);
    }
    free(buf);
    return ok;
}

// ── Serial command interface ───────────────────────────────────────────
static void printHelp() {
    Serial.println("Commands:");
    Serial.println("  help              this text");
    Serial.println("  info              model/firmware/serial/battery/paper");
    Serial.println("  test              print test pattern");
    Serial.println("  text <string>     print text");
    Serial.println("  feed <dots>       feed paper (0..255 dots)");
    Serial.println("  density <0|1|2>   print darkness");
    Serial.println("  autofeed <dots>   paper fed automatically after each");
    Serial.println("                    print (0 disables, default 75)");
    Serial.println("  img <W> <H>       print raw 1-bit bitmap: send");
    Serial.println("                    (W/8)*H bytes as hex afterwards");
    Serial.println("  wifi <ssid> <pw>  join WiFi (web frontend becomes");
    Serial.println("                    reachable on your LAN)");
    Serial.println("  ip                show web frontend URL");
    Serial.println("  cmd <hex...>      send raw bytes to FF02");
}

static void handleLine(const String &line) {
    String l = line;
    l.trim();
    if (!l.length()) return;

    int sp = l.indexOf(' ');
    String cmd = (sp < 0) ? l : l.substring(0, sp);
    String arg = (sp < 0) ? "" : l.substring(sp + 1);
    cmd.toLowerCase();

    if (cmd == "help") {
        printHelp();
    } else if (cmd == "info") {
        prn::queryModel();
        delay(200);
        prn::queryFirmware();
        delay(200);
        prn::querySerial();
        delay(200);
        prn::queryBattery();
        delay(200);
        prn::queryPaper();
    } else if (cmd == "test") {
        printTestPattern();
    } else if (cmd == "text") {
        if (arg.length()) printText(arg);
        else Serial.println("usage: text <string>");
    } else if (cmd == "feed") {
        prn::feedDots((uint16_t)arg.toInt());
    } else if (cmd == "autofeed") {
        prn::setAutoFeed((uint16_t)arg.toInt());
    } else if (cmd == "density") {
        prn::setDensity((uint8_t)arg.toInt());
    } else if (cmd == "img") {
        int sp2 = arg.indexOf(' ');
        if (sp2 < 0) { Serial.println("usage: img <W> <H>"); return; }
        int w = arg.substring(0, sp2).toInt();
        int h = arg.substring(sp2 + 1).toInt();
        if (w <= 0 || h <= 0 || w % 8 || w > PRINT_WIDTH) {
            Serial.printf("invalid size (W multiple of 8, max %d)\n",
                          PRINT_WIDTH);
            return;
        }
        readHexBitmap(w, h, (size_t)(w / 8) * h);
    } else if (cmd == "cmd") {
        // Parse hex byte list and send as-is (useful for protocol probing).
        static uint8_t buf[256];
        size_t n = 0;
        uint8_t cur = 0, nibbles = 0;
        for (size_t i = 0; i < arg.length() && n < sizeof(buf); ++i) {
            char ch = arg[i];
            uint8_t v;
            if (ch >= '0' && ch <= '9') v = ch - '0';
            else if (ch >= 'a' && ch <= 'f') v = ch - 'a' + 10;
            else if (ch >= 'A' && ch <= 'F') v = ch - 'A' + 10;
            else continue;
            cur = (cur << 4) | v;
            if (++nibbles == 2) { buf[n++] = cur; cur = 0; nibbles = 0; }
        }
        if (n) prn::sendRaw(buf, n);
        else Serial.println("usage: cmd 10 FF 40");
    } else if (cmd == "wifi") {
        int sp2 = arg.indexOf(' ');
        if (sp2 < 0) { Serial.println("usage: wifi <ssid> <password>"); return; }
        String ssid = arg.substring(0, sp2);
        String pass = arg.substring(sp2 + 1);
        Serial.printf("[NET] saving '%s' and joining...\n", ssid.c_str());
        web::connectSta(ssid, pass);
        Serial.println("Web frontend: " + web::url());
    } else if (cmd == "ip") {
        Serial.println("Web frontend: " + web::url());
    } else {
        Serial.println("unknown command; type help");
    }
}

// ── Setup / loop ───────────────────────────────────────────────────────
static bool g_buttonWasPressed = false;
static uint32_t g_lastStatusRefresh = 0;

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\nCrafts&Co 4777 ESP32 print driver");
    Serial.println("Type 'help' for commands. BOOT button prints test page.");

    pinMode(0, INPUT_PULLUP);  // BOOT button

    prn::begin();
    web::begin();
    Serial.println("Web frontend: " + web::url());
}

void loop() {
    prn::maintain();

    // Web print jobs: only the main loop touches BLE.
    uint16_t w, h;
    uint8_t density;
    if (web::jobPending()) {
        if (prn::printActive()) {
            // wait for the current print (serial-triggered) to finish
        } else if (prn::ready()) {
            const uint8_t *data = web::takeJob(w, h, density);
            if (data) {
                Serial.printf("[WEB] printing %ux%u raster\n", w, h);
                prn::setDensity(density);
                bool ok = prn::printBitmap(data, (size_t)(w / 8) * h, w, h);
                web::jobDone(ok, ok ? nullptr : prn::lastPrintError());
            }
        } else if (millis() - web::jobPendingSince() > 120000) {
            web::takeJob(w, h, density);  // drain
            web::jobDone(false, "timeout waiting for printer");
        }
    }

    // WiFi reconfiguration requested via POST /api/wifi
    if (web::applyWifiRequested()) web::applyWifi();

    // Periodic status refresh for the web frontend (when idle)
    if (prn::ready() && !prn::printActive() &&
        millis() - g_lastStatusRefresh > 30000) {
        g_lastStatusRefresh = millis();
        prn::refreshStatus();
    }

    // Serial CLI
    static String line;
    while (Serial.available()) {
        char ch = (char)Serial.read();
        if (ch == '\r') continue;
        if (ch == '\n') {
            handleLine(line);
            line = "";
        } else if (line.length() < 512) {
            line += ch;
        }
    }

    // BOOT button -> test print
    bool pressed = digitalRead(0) == LOW;
    if (pressed && !g_buttonWasPressed) {
        Serial.println("[BTN] test print");
        printTestPattern();
    }
    g_buttonWasPressed = pressed;

    delay(5);
}
