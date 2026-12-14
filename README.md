# Crafts&Co 4777 – ESP32 print driver

Firmware for the **ESP32-WROOM-32** that drives the **Crafts & Co 4777**
mini thermal printer (Action 3210817) over BLE. The printer advertises as
`CRAFTS&CO|4777_BLE` and speaks a Lujiang-family protocol (same family as
the Crafts & Co 3128): ESC/POS-style raster wrapped in vendor enable/stop
commands.

## Protocol summary (verified against this unit)

GATT (service `FF00`):

| UUID  | Properties     | Purpose                          |
|-------|----------------|----------------------------------|
| `FF01`| notify         | command responses (ASCII / status)|
| `FF02`| write, write-NR| commands and raster data         |
| `FF03`| notify         | unsolicited status messages      |

Print sequence:

1. `10 FF F1 03` – enable print job
2. 12 × `00` – wake preamble
3. `1D 76 30 00 xL xH yL yH` + 1-bit bitmap – raster image
   (384 px wide = 48 bytes/row, MSB leftmost, bit set = black)
4. `1B 4A n` – feed paper (optional)
5. `10 FF F1 45` – end print job

Other commands: density `10 FF 10 00 n`, paper status `10 FF 40`,
battery `10 FF 50 F1`, model/firmware/serial `10 FF 20 F0/F1/F2`.
Raster data is written in MTU-sized chunks with ~12 ms pacing so the
printer's small receive buffer doesn't overflow.

## Firmware

- `src/printer.h/.cpp` – BLE connection + protocol driver (scan, connect,
  reconnect, chunked writes, status decoding)
- `src/main.cpp` – serial command interface, test pattern, text renderer,
  BOOT-button test print
- `tools/img2hex.py` – converts images on the PC to the hex stream the
  `img` command expects
- `print.py` – independent Linux/PC BLE client (bleak), useful for testing
  the same protocol from a computer

## Build and flash

```bash
pio run
pio run -t upload
pio device monitor -b 115200
```

## Using the printer

1. Power on the printer and close the manufacturer's phone app (the
   printer accepts only one BLE central). The ESP32 connects automatically
   and reconnects after drops; watch for `[PRN] connected, printer ready`.
2. In the serial monitor type `help`. Useful commands:

```
info              model / firmware / serial / battery / paper status
test              print the built-in test pattern
text Hello World  print text (5x7 font, 3x scale)
feed 80           feed paper by 80 dots
density 2         darkest print
img 384 300       print a raw bitmap (see below)
cmd 10 FF 40      send arbitrary bytes (for protocol probing)
wifi <ssid> <pw>  join WiFi for the web frontend
ip                show the web frontend URL
```

3. Pressing the **BOOT button** on the ESP32 prints the test pattern
   without a PC.

### Printing an image from the PC

```bash
python3 tools/img2hex.py photo.png --dither > /tmp/img.hex
stty -F /dev/ttyUSB0 115200 raw -echo
echo "img 384 300" > /dev/ttyUSB0     # match the size printed by img2hex
cat /tmp/img.hex > /dev/ttyUSB0
```

Close the monitor while doing this, or use two terminal windows.

## Web frontend

With WiFi configured (serial: `wifi <ssid> <password>`, POST `/api/wifi`, or
the WiFiManager portal), the firmware serves a browser frontend:

- Without working credentials it opens a **WiFiManager captive portal**:
  join the AP **ESP32-4777** and the setup page opens automatically
  (otherwise `http://192.168.4.1`). Credentials are stored and the device
  reboots onto your LAN.
- The same portal is used when a join attempt fails, and it can also be
  reconfigured from the web UI or `/api/wifi` at any time.
- On your LAN: `http://craftsco4777.local` or the IP printed by `ip`.

Features: text printing with font family/size/bold selection and live
preview, image upload with Floyd–Steinberg/Bayer dithering or threshold,
invert, density selection, live printer status (model, firmware, serial,
battery, paper) and print progress.

The browser does the graphics (text rendering, scaling, dithering to 1-bit)
and POSTs a ready raster to the ESP32, keeping MCU memory use low.

## HTTP API

| Endpoint | Method | Description |
|---|---|---|
| `/api/status` | GET | JSON: connected, model, firmware, serial, battery, paper, printing, sent, total, error, ip |
| `/api/print/text` | POST | Print text. Form args `text`, `scale` (1–5), `density` (0–2), or JSON body `{"text":"...","scale":3}` (header `Content-Type: application/json` required for JSON). Rendered with the built-in 5×7 font: ASCII, German umlauts/ß, dashes, curly quotes, `…`, `•`, `€`; unknown characters become `?`. |
| `/api/print/image` | POST | Print a 1-bit raster (MSB first, bit set = black). Headers `X-Width`, `X-Height` (px, width multiple of 8, max 384×1000), optional `X-Density`. Body: multipart/form-data with a file part named `raster` containing the raw bitmap (preferred — streamed, no size overhead), or a plain text body with base64 of the bitmap. Example: `curl -F raster=@raster.bin -H "X-Width: 384" -H "X-Height: 300" http://craftsco4777.local/api/print/image` |
| `/api/wifi` | POST | `ssid=&pass=` — store credentials and join. On failure the config portal reopens. |
| `/api/settings` | POST | `autofeed=0..255` — paper dots fed after each print (0 = off); `theme=classic\|win95\|win1\|matrix` — web UI theme (Windows 95 / Windows 1.0 / Matrix looks). Current values are included in `/api/status` as `autofeed` and `theme`. |
| `/api/factory-reset` | POST | Erases stored WiFi credentials and settings, restarts the device into the WiFiManager setup portal. |

Examples:

```bash
curl http://craftsco4777.local/api/status
# form-encoded (simplest):
curl -X POST http://craftsco4777.local/api/print/text \
     -d "text=Grüße aus Köln — ÄÖÜ äöü ß&scale=4&density=1"
# or JSON — the Content-Type header is required, otherwise the body is
# parsed as form data and the text is lost:
curl -X POST http://craftsco4777.local/api/print/text \
     -H "Content-Type: application/json" \
     -d '{"text":"Grüße — ÄÖÜäöüß","scale":3}'
```

## Hardware

The following hardware was tested:

**MicroControllers:**

- ESP32-WROOM-32 (BLE 4.2)

**Printers:**

- Crafts&Co 4777, firmware V3.1.10 (`CRAFTS&CO|4777_BLE`)


## License

Copyright (C) 2026 Martin Köhler

This firmware and its web frontend are free software: you can redistribute
them and/or modify them under the terms of the **GNU General Public License
as published by the Free Software Foundation, either version 3 of the
License, or (at your option) any later version** (GPL-3.0-or-later).
The full license text is in [`COPYING`](COPYING).

This program is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
more details.

### Third-party assets

| Asset | License | Notes |
|---|---|---|
| `web/fonts/MedievalSharp-mini.woff2` | [SIL Open Font License 1.1](web/fonts/OFL.txt) | MedievalSharp © 2011 wmk69 (Wojciech Kalinowski), subsetted to Latin from the Google Fonts release; embedded as a data URL in the frontend. |
| NimBLE-Arduino, Arduino-ESP32 core | Apache-2.0 / LGPL-2.1 | Linked as PlatformIO dependencies, not part of this source tree. |
| Classic 5×7 GLCD font (base ASCII glyphs in `src/canvas.h`) | Public domain | The umlaut/typographic glyphs added on top are original and GPL-3.0-or-later like the rest of the code. |
