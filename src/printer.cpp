// SPDX-License-Identifier: GPL-3.0-or-later
#include "printer.h"

namespace prn {

const char *const TARGET_PREFIX = "CRAFTS&CO|4777";

namespace {

const NimBLEUUID kServiceUuid("0000ff00-0000-1000-8000-00805f9b34fb");
const NimBLEUUID kWriteUuid("0000ff02-0000-1000-8000-00805f9b34fb");
const NimBLEUUID kNotifyUuid("0000ff01-0000-1000-8000-00805f9b34fb");
const NimBLEUUID kStatusUuid("0000ff03-0000-1000-8000-00805f9b34fb");

NimBLEClient *g_client = nullptr;
NimBLERemoteCharacteristic *g_writeChar = nullptr;
NimBLEAddress g_targetAddr;                      // matched printer address
String g_targetName;
volatile bool g_scanMatched = false;
bool g_connecting = false;
uint32_t g_scanStarted = 0;
bool g_scanDebug = true;  // log every device seen; toggle with serial 'debug'

void setScanDebug(bool on) { g_scanDebug = on; }

// ── Status cache ────────────────────────────────────────────────────────
Status g_status;
enum Query { Q_NONE, Q_MODEL, Q_FW, Q_SERIAL, Q_BAT, Q_PAPER };
volatile Query g_lastQuery = Q_NONE;

// ── Print job progress ──────────────────────────────────────────────────
volatile bool g_prActive = false;
volatile uint32_t g_prSent = 0;
volatile uint32_t g_prTotal = 0;
char g_prErr[64] = "";

void logRxHex(const char *tag, const uint8_t *data, size_t len) {
    Serial.printf("[RX %s] %u bytes: ", tag, (unsigned)len);
    for (size_t i = 0; i < len; ++i) Serial.printf("%02X ", data[i]);
    // Append printable ASCII where present (model / version / serial answers).
    Serial.print("  |");
    for (size_t i = 0; i < len; ++i) {
        char c = (char)data[i];
        Serial.print(isprint((int)c) ? c : '.');
    }
    Serial.println("|");
}

void decodeRx(const NimBLEUUID &uuid, const uint8_t *data, size_t len) {
    if (uuid == kStatusUuid) {
        logRxHex("FF03 status", data, len);
        return;
    }
    if (uuid != kNotifyUuid) return;

    logRxHex("FF01", data, len);

    // Known query answers (Lujiang family, cf. reverse engineering notes):
    //   paper   : single byte, bit2 set = out of paper
    //   battery : 00 nn       -> nn = charge level in percent
    //   model/firmware/serial : printable ASCII, routed by last query
    if (len == 1) {
        g_status.paper = !(data[0] & 0x04);
        g_status.valid = true;
        g_lastQuery = Q_NONE;
        if (data[0] & 0x04) Serial.println("  [status] PAPER OUT");
        else                Serial.println("  [status] paper OK");
    } else if (len == 2 && data[0] == 0x00 && data[1] <= 100) {
        g_status.battery = data[1];
        g_status.valid = true;
        g_lastQuery = Q_NONE;
        Serial.printf("  [status] battery %u%%\n", data[1]);
    } else if (len >= 2 && len < sizeof(g_status.model) + 8) {
        // printable ASCII answer -> route by the query that caused it
        bool printable = true;
        for (size_t i = 0; i < len; ++i)
            if (!isprint((int)data[i])) { printable = false; break; }
        if (printable) {
            switch (g_lastQuery) {
                case Q_MODEL:
                    strlcpy(g_status.model, (const char *)data,
                            sizeof(g_status.model));
                    break;
                case Q_SERIAL:
                    strlcpy(g_status.serial, (const char *)data,
                            sizeof(g_status.serial));
                    break;
                default:
                    if (data[0] == 'V' || g_lastQuery == Q_FW)
                        strlcpy(g_status.firmware, (const char *)data,
                                sizeof(g_status.firmware));
                    else
                        strlcpy(g_status.serial, (const char *)data,
                                sizeof(g_status.serial));
                    break;
            }
            g_status.valid = true;
        }
        g_lastQuery = Q_NONE;
    }
}

void notifyCallback(NimBLERemoteCharacteristic *chr, uint8_t *data,
                    size_t len, bool isNotify) {
    (void)isNotify;
    decodeRx(chr->getUUID(), data, len);
}

class ScanCallbacks : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice *advertised) override {
        String name = advertised->getName().c_str();
        if (!name.startsWith(TARGET_PREFIX)) return;

        Serial.printf("[FOUND] %s  address=%s  RSSI=%d\n",
                      name.c_str(),
                      advertised->getAddress().toString().c_str(),
                      advertised->getRSSI());

        // Two devices share the prefix: the plain advert (no GATT) and the
        // "..._BLE" advert (the real printer interface). Prefer the _BLE one;
        // fall back to the other only if no _BLE advert shows up.
        bool strong = name.endsWith("_BLE");
        if (g_scanMatched && !(strong && !g_targetName.endsWith("_BLE")))
            return;

        g_targetAddr = advertised->getAddress();
        g_targetName = name;
        g_scanMatched = true;
    }
};

size_t chunkSize() {
    // write-without-response payload is capped by the *negotiated* ATT MTU.
    size_t mtu = g_client ? (size_t)g_client->getMTU()
                          : (size_t)NimBLEDevice::getMTU();
    if (mtu < 23) mtu = 23;  // ATT minimum
    size_t chunk = mtu - 3;
    return (chunk > 512) ? 512 : chunk;
}

char g_writeErr[64] = "";
const char *lastWriteError() { return g_writeErr; }

// Optional per-chunk progress hook (used by printBitmap to update g_prSent).
void (*g_progressHook)(size_t sent) = nullptr;

bool writeChunked(const uint8_t *data, size_t len, uint32_t pacingMs,
                  bool withResponse = false) {
    if (!g_writeChar) return false;
    // Chunk size is capped by the negotiated MTU-3 in both modes; with
    // response enabled the printer's ACKs additionally pace the transfer.
    const size_t chunk = chunkSize();
    size_t sent = 0;
    while (sent < len) {
        if (!g_client || !g_client->isConnected()) {
            Serial.printf("[PRN] connection lost during write at %u/%u\n",
                          (unsigned)sent, (unsigned)len);
            g_writeChar = nullptr;
            strlcpy(g_writeErr, "connection lost during write",
                    sizeof(g_writeErr));
            return false;
        }
        size_t n = (len - sent < chunk) ? (len - sent) : chunk;
        bool ok = false;
        int err = 0;
        // Retry with backoff: the BLE ACL buffers fill up faster than the
        // printer drains them, and a failed write must be retried.
        for (int tries = 0; tries < 30 && !ok; ++tries) {
            ok = g_writeChar->writeValue(data + sent, n, withResponse);
            if (!ok) {
                err = g_client ? g_client->getLastError() : 0;
                delay(10 + tries * 5);
            }
        }
        if (!ok) {
            Serial.printf("[PRN] write to FF02 failed at %u/%u "
                          "(chunk %u, err %d)\n",
                          (unsigned)sent, (unsigned)len, (unsigned)n, err);
            snprintf(g_writeErr, sizeof(g_writeErr),
                     "write failed at %u/%u (err %d)",
                     (unsigned)sent, (unsigned)len, err);
            return false;
        }
        sent += n;
        if (g_progressHook) g_progressHook(sent);
        delay(pacingMs);  // keep the printer's small receive buffer happy
    }
    return true;
}

bool connectTo(const NimBLEAddress &addr) {
    Serial.printf("[PRN] connecting to %s\n", addr.toString().c_str());
    if (g_client) {  // clean up a stale client after an unexpected drop
        NimBLEDevice::deleteClient(g_client);
        g_client = nullptr;
        g_writeChar = nullptr;
    }
    g_client = NimBLEDevice::createClient();
    g_client->setConnectTimeout(8000);  // milliseconds!
    if (!g_client->connect(addr)) {
        Serial.println("[PRN] connect failed");
        NimBLEDevice::deleteClient(g_client);
        g_client = nullptr;
        return false;
    }

    auto *svc = g_client->getService(kServiceUuid);
    if (!svc) {
        Serial.println("[PRN] FF00 service not found");
        g_client->disconnect();
        return false;
    }

    g_writeChar = svc->getCharacteristic(kWriteUuid);
    if (!g_writeChar || !g_writeChar->canWriteNoResponse()) {
        Serial.println("[PRN] FF02 write characteristic not found");
        g_client->disconnect();
        return false;
    }

    Serial.printf("[PRN] negotiated MTU: %u (chunk payload %u bytes)\n",
                  g_client->getMTU(), (unsigned)chunkSize());

    if (auto *c = svc->getCharacteristic(kNotifyUuid))
        c->subscribe(true, notifyCallback);
    if (auto *c = svc->getCharacteristic(kStatusUuid))
        c->subscribe(true, notifyCallback);

    Serial.println("[PRN] connected, printer ready");
    return true;
}

void disconnect() __attribute__((unused));
void disconnect() {
    if (g_client) {
        NimBLEDevice::deleteClient(g_client);
        g_client = nullptr;
    }
    g_writeChar = nullptr;
}

bool simpleCommand(const uint8_t *cmd, size_t len, uint32_t settleMs = 100) {
    if (!ready()) {
        Serial.println("[PRN] printer not connected");
        return false;
    }
    bool ok = writeChunked(cmd, len, 4);
    if (ok && settleMs) delay(settleMs);  // give the printer time to answer
    return ok;
}

}  // namespace

void begin() {
    NimBLEDevice::init("ESP32-4777");
    NimBLEDevice::setPower(ESP_PWR_LVL_P9);
    NimBLEDevice::setMTU(517);  // negotiate large writes; chunkSize() clamps

    NimBLEScan *scan = NimBLEDevice::getScan();
    scan->setScanCallbacks(new ScanCallbacks(), false);
    scan->setActiveScan(true);
    scan->setDuplicateFilter(0);  // keep scan responses (device name) flowing
    scan->setInterval(45);
    scan->setWindow(15);
}

bool ready() { return g_client && g_client->isConnected() && g_writeChar; }

Status getStatus() { return g_status; }

void refreshStatus() {
    if (!ready()) return;
    queryModel();
    queryFirmware();
    querySerial();
    queryBattery();
    queryPaper();
}

bool printActive() { return g_prActive; }
uint32_t printSent() { return g_prSent; }
uint32_t printTotal() { return g_prTotal; }
const char *lastPrintError() { return g_prErr; }

void maintain() {
    if (ready()) return;
    if (g_connecting) return;

    NimBLEScan *scan = NimBLEDevice::getScan();

    // A scan match was queued: stop scanning and connect.
    if (g_scanMatched) {
        g_scanMatched = false;
        g_connecting = true;
        scan->stop();
        if (connectTo(g_targetAddr)) {
            g_connecting = false;
            return;
        }
        g_connecting = false;
        delay(1000);
        return;
    }

    // Continuous scan (duration 0 = run until stopped); reconnect attempts
    // pick up matches from the scan callback. Restart every 15 s to flush
    // any controller/host filter state, like the proven inspector firmware.
    if (!scan->isScanning()) {
        scan->start(0, false, true);
        g_scanStarted = millis();
    } else if (millis() - g_scanStarted > 15000) {
        scan->start(0, false, true);  // restart=true clears results + filters
        g_scanStarted = millis();
    }
}

bool sendRaw(const uint8_t *data, size_t len, uint32_t settleMs) {
    if (!ready()) {
        Serial.println("[PRN] printer not connected");
        return false;
    }
    bool ok = writeChunked(data, len, 4);
    if (ok && settleMs) delay(settleMs);
    return ok;
}

void queryModel()      { const uint8_t c[] = {0x10, 0xFF, 0x20, 0xF0}; simpleCommand(c, sizeof(c)); }
void queryFirmware()   { const uint8_t c[] = {0x10, 0xFF, 0x20, 0xF1}; simpleCommand(c, sizeof(c)); }
void querySerial()     { const uint8_t c[] = {0x10, 0xFF, 0x20, 0xF2}; simpleCommand(c, sizeof(c)); }
void queryBattery()    { const uint8_t c[] = {0x10, 0xFF, 0x50, 0xF1}; simpleCommand(c, sizeof(c)); }
void queryPaper()      { const uint8_t c[] = {0x10, 0xFF, 0x40};       simpleCommand(c, sizeof(c)); }

void setDensity(uint8_t level) {
    if (level > 2) level = 2;
    const uint8_t c[] = {0x10, 0xFF, 0x10, 0x00, level};
    simpleCommand(c, sizeof(c), 100);
    Serial.printf("[PRN] density set to %u\n", level);
}

static uint16_t g_autoFeed = 75;

void setAutoFeed(uint16_t dots) {
    g_autoFeed = (dots > 255) ? 255 : dots;
    Serial.printf("[PRN] auto-feed set to %u dots\n", g_autoFeed);
}

uint16_t autoFeedDots() { return g_autoFeed; }

void feedDots(uint16_t dots) {
    if (dots > 255) dots = 255;
    const uint8_t c[] = {0x1B, 0x4A, (uint8_t)dots};
    simpleCommand(c, sizeof(c), 100);
}

void printJobStart() {
    if (!ready()) return;
    const uint8_t enable[] = {0x10, 0xFF, 0xF1, 0x03};
    writeChunked(enable, sizeof(enable), 4);
    delay(60);
    const uint8_t wake[12] = {0};  // 12 zero bytes: printer wake preamble
    writeChunked(wake, sizeof(wake), 4);
    delay(60);
}

void printJobEnd() {
    if (!ready()) return;
    delay(300);  // let the head finish before the stop command
    const uint8_t stop[] = {0x10, 0xFF, 0xF1, 0x45};
    writeChunked(stop, sizeof(stop), 4);
}

bool printBitmap(const uint8_t *bitmap, size_t bitmapLen,
                 uint16_t widthPx, uint16_t heightPx) {
    g_prErr[0] = 0;
    if (!ready()) {
        Serial.println("[PRN] printer not connected");
        strlcpy(g_prErr, "printer not connected", sizeof(g_prErr));
        return false;
    }
    if (widthPx % 8 || bitmapLen < (size_t)(widthPx / 8) * heightPx) {
        Serial.println("[PRN] bitmap size mismatch");
        strlcpy(g_prErr, "bitmap size mismatch", sizeof(g_prErr));
        return false;
    }

    g_prActive = true;
    g_prSent = 0;
    g_prTotal = bitmapLen;
    g_progressHook = [](size_t sent) { g_prSent = sent; };

    auto fail = [&](const char *msg) {
        strlcpy(g_prErr, msg, sizeof(g_prErr));
        g_prActive = false;
        g_progressHook = nullptr;
        return false;
    };

    printJobStart();

    uint8_t header[8] = {0x1D, 0x76, 0x30, 0x00,
                         (uint8_t)(widthPx / 8), 0x00,
                         (uint8_t)(heightPx & 0xFF), (uint8_t)(heightPx >> 8)};
    if (!writeChunked(header, sizeof(header), 4))
        return fail("write failed (header)");

    Serial.printf("[PRN] sending raster %ux%u (%u bytes)\n",
                  widthPx, heightPx, (unsigned)bitmapLen);
    uint32_t t0 = millis();
    // Write-with-response: the printer ACKs each write, pacing the transfer
    // to what it can actually accept and avoiding receive-buffer overruns.
    if (!writeChunked(bitmap, bitmapLen, 4, true))
        return fail(lastWriteError()[0] ? lastWriteError() : "write failed");

    g_progressHook = nullptr;
    Serial.printf("[PRN] raster sent in %lu ms\n", (unsigned long)(millis() - t0));
    g_prSent = g_prTotal;

    // Automatic paper feed after the raster, before the stop command
    // (matches the reference client's sequence: raster -> feed -> stop).
    if (g_autoFeed) feedDots(g_autoFeed);

    printJobEnd();
    g_prActive = false;
    return true;
}

}  // namespace prn
