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

## Hardware

- ESP32-WROOM-32 (BLE 4.2)
- Crafts&Co 4777, firmware V3.1.10 (`CRAFTS&CO|4777_BLE`)
