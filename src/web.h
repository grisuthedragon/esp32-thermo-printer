// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <Arduino.h>

// WiFi + web frontend for the Crafts&Co 4777 print driver.
//
// Runs its own FreeRTOS task so the HTTP status API stays responsive while
// prints are in progress on the main loop. Print jobs are queued here and
// executed by the main loop (the only task allowed to touch BLE).

namespace web {

// Start WiFi (STA with stored credentials, else open AP) and the HTTP task.
void begin();

// URL of the frontend (IP or http://craftsco4777.local).
String url();

// ── Job queue (filled by HTTP handlers, drained by the main loop) ───────

// Returns a pointer to the queued raster job and marks it active, or
// nullptr if no job is waiting. width/height in px, density 0-2.
const uint8_t *takeJob(uint16_t &width, uint16_t &height, uint8_t &density);

// Call when the taken job has been printed (or failed).
void jobDone(bool ok, const char *error = nullptr);

// True if a job is waiting for the printer to come back (timeout applies).
bool jobPending();
uint32_t jobPendingSince();

// ── WiFi reconfiguration (serial command path) ──────────────────────────
void connectSta(const String &ssid, const String &pass);  // blocking ~12 s
bool applyWifiRequested();  // consumed flag set by POST /api/wifi
void applyWifi();

}  // namespace web
