#include <Arduino.h>
#include "printer.h"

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
//   img 384 300       print a raw 1-bit bitmap; follow with
//                     (384/8)*300 = 14400 bytes as hex digits
//   cmd 10 FF 40      send arbitrary bytes to the printer (FF02)
//
// The BOOT button (GPIO0) prints the test pattern without a PC.

#define PRINT_WIDTH 384     // printer head width in pixels
#define WIDTH_BYTES (PRINT_WIDTH / 8)

// ── Built-in 5x7 font (classic GLCD font, columns LSB=top) ─────────────
struct Glyph { char ch; uint8_t col[5]; };

static const Glyph kFont[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}}, {'!', {0x00, 0x00, 0x5F, 0x00, 0x00}},
    {'"', {0x00, 0x07, 0x00, 0x07, 0x00}}, {'#', {0x14, 0x7F, 0x14, 0x7F, 0x14}},
    {'$', {0x24, 0x2A, 0x7F, 0x2A, 0x12}}, {'%', {0x23, 0x13, 0x08, 0x64, 0x62}},
    {'&', {0x36, 0x49, 0x55, 0x22, 0x50}}, {'\'', {0x00, 0x05, 0x03, 0x00, 0x00}},
    {'(', {0x00, 0x1C, 0x22, 0x41, 0x00}}, {')', {0x00, 0x41, 0x22, 0x1C, 0x00}},
    {'*', {0x14, 0x08, 0x3E, 0x08, 0x14}}, {'+', {0x08, 0x08, 0x3E, 0x08, 0x08}},
    {',', {0x00, 0x50, 0x30, 0x00, 0x00}}, {'-', {0x08, 0x08, 0x08, 0x08, 0x08}},
    {'.', {0x00, 0x60, 0x60, 0x00, 0x00}}, {'/', {0x20, 0x10, 0x08, 0x04, 0x02}},
    {'0', {0x3E, 0x51, 0x49, 0x45, 0x3E}}, {'1', {0x00, 0x42, 0x7F, 0x40, 0x00}},
    {'2', {0x42, 0x61, 0x51, 0x49, 0x46}}, {'3', {0x21, 0x41, 0x45, 0x4B, 0x31}},
    {'4', {0x18, 0x14, 0x12, 0x7F, 0x10}}, {'5', {0x27, 0x45, 0x45, 0x45, 0x39}},
    {'6', {0x3C, 0x4A, 0x49, 0x49, 0x30}}, {'7', {0x01, 0x71, 0x09, 0x05, 0x03}},
    {'8', {0x36, 0x49, 0x49, 0x49, 0x36}}, {'9', {0x06, 0x49, 0x49, 0x29, 0x1E}},
    {':', {0x00, 0x36, 0x36, 0x00, 0x00}}, {';', {0x00, 0x56, 0x36, 0x00, 0x00}},
    {'<', {0x08, 0x14, 0x22, 0x41, 0x00}}, {'=', {0x14, 0x14, 0x14, 0x14, 0x14}},
    {'>', {0x00, 0x41, 0x22, 0x14, 0x08}}, {'?', {0x02, 0x01, 0x51, 0x09, 0x06}},
    {'@', {0x32, 0x49, 0x79, 0x41, 0x3E}}, {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}}, {'C', {0x3E, 0x41, 0x41, 0x41, 0x22}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}}, {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}}, {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}}, {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {'J', {0x20, 0x40, 0x41, 0x3F, 0x01}}, {'K', {0x7F, 0x08, 0x14, 0x22, 0x41}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}}, {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {'N', {0x7F, 0x04, 0x08, 0x10, 0x7F}}, {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}},
    {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}}, {'Q', {0x3E, 0x41, 0x51, 0x21, 0x5E}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}}, {'S', {0x46, 0x49, 0x49, 0x49, 0x31}},
    {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}}, {'U', {0x3F, 0x40, 0x40, 0x40, 0x3F}},
    {'V', {0x1F, 0x20, 0x40, 0x20, 0x1F}}, {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'X', {0x63, 0x14, 0x08, 0x14, 0x63}}, {'Y', {0x07, 0x08, 0x70, 0x08, 0x07}},
    {'Z', {0x61, 0x51, 0x49, 0x45, 0x43}}, {'[', {0x00, 0x7F, 0x41, 0x41, 0x00}},
    {'\\', {0x02, 0x04, 0x08, 0x10, 0x20}}, {']', {0x00, 0x41, 0x41, 0x7F, 0x00}},
    {'^', {0x04, 0x02, 0x01, 0x02, 0x04}}, {'_', {0x40, 0x40, 0x40, 0x40, 0x40}},
    {'`', {0x00, 0x01, 0x02, 0x04, 0x00}}, {'a', {0x20, 0x54, 0x54, 0x54, 0x78}},
    {'b', {0x7F, 0x48, 0x44, 0x44, 0x38}}, {'c', {0x38, 0x44, 0x44, 0x44, 0x20}},
    {'d', {0x38, 0x44, 0x44, 0x48, 0x7F}}, {'e', {0x38, 0x54, 0x54, 0x54, 0x18}},
    {'f', {0x08, 0x7E, 0x09, 0x01, 0x02}}, {'g', {0x0C, 0x52, 0x52, 0x52, 0x3E}},
    {'h', {0x7F, 0x08, 0x04, 0x04, 0x78}}, {'i', {0x00, 0x44, 0x7D, 0x40, 0x00}},
    {'j', {0x20, 0x40, 0x44, 0x3D, 0x00}}, {'k', {0x7F, 0x10, 0x28, 0x44, 0x00}},
    {'l', {0x00, 0x41, 0x7F, 0x40, 0x00}}, {'m', {0x7C, 0x04, 0x18, 0x04, 0x78}},
    {'n', {0x7C, 0x08, 0x04, 0x04, 0x78}}, {'o', {0x38, 0x44, 0x44, 0x44, 0x38}},
    {'p', {0x7C, 0x14, 0x14, 0x14, 0x08}}, {'q', {0x08, 0x14, 0x14, 0x18, 0x7C}},
    {'r', {0x7C, 0x08, 0x04, 0x04, 0x08}}, {'s', {0x48, 0x54, 0x54, 0x54, 0x20}},
    {'t', {0x04, 0x3F, 0x44, 0x40, 0x20}}, {'u', {0x3C, 0x40, 0x40, 0x20, 0x7C}},
    {'v', {0x1C, 0x20, 0x40, 0x20, 0x1C}}, {'w', {0x3C, 0x40, 0x30, 0x40, 0x3C}},
    {'x', {0x44, 0x28, 0x10, 0x28, 0x44}}, {'y', {0x0C, 0x50, 0x50, 0x50, 0x3C}},
    {'z', {0x44, 0x64, 0x54, 0x4C, 0x44}}, {'{', {0x00, 0x08, 0x36, 0x41, 0x00}},
    {'|', {0x00, 0x00, 0x7F, 0x00, 0x00}}, {'}', {0x00, 0x41, 0x36, 0x08, 0x00}},
    {'~', {0x08, 0x04, 0x08, 0x10, 0x08}},
};

static const Glyph *findGlyph(char c) {
    for (auto &g : kFont)
        if (g.ch == c) return &g;
    return findGlyph('?');
}

// A 1-bit canvas: width must be a multiple of 8, MSB = leftmost, 1 = black.
class Canvas {
public:
    Canvas(uint16_t w, uint16_t h)
        : m_w(w), m_h(h), m_rowBytes(w / 8),
          m_buf((uint8_t *)calloc(m_rowBytes * h, 1)) {}
    ~Canvas() { free(m_buf); }
    bool ok() const { return m_buf != nullptr; }
    uint16_t width() const { return m_w; }
    uint16_t height() const { return m_h; }
    size_t byteLen() const { return (size_t)m_rowBytes * m_h; }
    const uint8_t *data() const { return m_buf; }
    uint8_t *row(uint16_t y) { return m_buf + (size_t)y * m_rowBytes; }

    void setPixel(int x, int y) {
        if (x < 0 || y < 0 || x >= m_w || y >= m_h) return;
        row(y)[x / 8] |= 0x80 >> (x & 7);
    }

    void drawText(const char *text, int x, int y, int scale = 1) {
        for (const char *p = text; *p; ++p) {
            const Glyph *g = findGlyph(*p);
            for (int cx = 0; cx < 5; ++cx)
                for (int cy = 0; cy < 7; ++cy)
                    if ((g->col[cx] >> cy) & 1)
                        for (int sy = 0; sy < scale; ++sy)
                            for (int sx = 0; sx < scale; ++sx)
                                setPixel(x + cx * scale + sx,
                                         y + cy * scale + sy);
            x += 6 * scale;
        }
    }

private:
    uint16_t m_w, m_h, m_rowBytes;
    uint8_t *m_buf;
};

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
    for (size_t i = 0; i < text.length(); ++i) {  // crude wrap
        if (text[i] == '\n' || cur == charsPerLine) { lines++; cur = 0; }
        else cur++;
    }
    const int lineH = 8 * scale;
    Canvas c(PRINT_WIDTH, lines * lineH + 8);
    if (!c.ok()) { Serial.println("out of memory"); return; }

    int x = 4, y = 4;
    for (size_t i = 0; i < text.length(); ++i) {
        char ch = text[i];
        if (ch == '\n' || x + 6 * scale > PRINT_WIDTH - 4) {
            x = 4; y += lineH;
            if (ch == '\n') continue;
        }
        c.drawText(String(ch).c_str(), x, y, scale);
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
    } else {
        Serial.println("unknown command; type help");
    }
}

// ── Setup / loop ───────────────────────────────────────────────────────
static bool g_buttonWasPressed = false;

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\nCrafts&Co 4777 ESP32 print driver");
    Serial.println("Type 'help' for commands. BOOT button prints test page.");

    pinMode(0, INPUT_PULLUP);  // BOOT button

    prn::begin();
}

void loop() {
    prn::maintain();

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
