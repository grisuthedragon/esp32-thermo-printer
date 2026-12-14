// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>
#include <NimBLEDevice.h>

// Crafts&Co 4777 BLE thermal printer driver (Lujiang-family protocol).
//
// GATT layout (verified on unit 10:22:33:df:5f:e7, firmware V3.1.10):
//   service  FF00
//     FF01   notify  - command responses
//     FF02   write   - commands / raster data
//     FF03   notify  - unsolicited status messages
//
// Protocol (same family as Crafts&Co 3128 / LuckPrinter):
//   print start : 10 FF F1 03, then 12 x 0x00 wake bytes
//   raster      : 1D 76 30 00 xL xH yL yH <1-bit bitmap, MSB first, 1=black>
//   feed        : 1B 4A n
//   print stop  : 10 FF F1 45
//   density     : 10 FF 10 00 n        (0=light, 1=normal, 2=dark)
//   paper query : 10 FF 40             (00 = paper, 04 = no paper)
//   battery     : 10 FF 50 F1          (byte[1] = percent)
//   model       : 10 FF 20 F0
//   firmware    : 10 FF 20 F1
//   serial      : 10 FF 20 F2

namespace prn {

// Advertised name prefix of the printer's BLE interface
// ("CRAFTS&CO|4777_BLE"; the plain "CRAFTS&CO|4777" advert has no GATT).
extern const char *const TARGET_PREFIX;

// Bluetooth stack init. Call once from setup().
void begin();

// Connection state machine. Call from loop(); keeps the link alive and
// reconnects (scan -> connect -> resubscribe) after a drop.
void maintain();

bool ready();  // true when connected and FF02/FF01/FF03 resolved

// Send arbitrary bytes to FF02 (chunked to the negotiated MTU).
bool sendRaw(const uint8_t *data, size_t len, uint32_t settleMs = 60);

// Status / info queries. Responses arrive as notifications and are logged
// by the driver itself.
void queryModel();
void queryFirmware();
void querySerial();
void queryBattery();
void queryPaper();
void setDensity(uint8_t level);   // 0 = light, 1 = normal, 2 = dark
void setAutoFeed(uint16_t dots);  // paper feed after each print (default 75)
uint16_t autoFeedDots();          // current auto-feed setting
void feedDots(uint16_t dots);     // ESC/POS print-and-feed, 0..255 dots

// Print job framing: enable + wake before raster data, stop afterwards.
void printJobStart();
void printJobEnd();

// Send a 1-bit raster image. bitmap is packed rows, MSB = leftmost pixel,
// bit set = black. widthBytes = widthPx / 8 (widthPx should be a multiple
// of 8, printer head is 384 px). Returns false if not connected.
bool printBitmap(const uint8_t *bitmap, size_t bitmapLen,
                 uint16_t widthPx, uint16_t heightPx);

// ── Status cache (filled from notifications; readable from any task) ────
struct Status {
    char model[24] = "";
    char firmware[16] = "";
    char serial[24] = "";
    uint8_t battery = 0;   // percent, 0 = unknown
    bool paper = true;
    bool valid = false;    // any status received yet
};

// Copy of the cached status (thread-safe enough for display purposes).
Status getStatus();

// Trigger all status queries (blocking ~1 s; call only when idle).
void refreshStatus();

// ── Print job progress (set by printBitmap; readable from any task) ─────
bool     printActive();
uint32_t printSent();
uint32_t printTotal();
const char *lastPrintError();

}  // namespace prn
