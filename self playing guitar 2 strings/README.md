# Self playing guitar · 2 strings (guitar_robot3)

Two strings, one ESP32 DevKit V1 (WROOM-32, CP2102, 30 pins) per string. Both boards run the **same firmware**; a jumper on D4 tells each board which string it is. Each string is a copy of the Bowden one-string machine (`next/single-string-bowden`, which stays untouched).

- String 1 = E4 (high E), string 2 = B3 (B string).
- Per string: slide stepper + press stepper (TMC2209, 1600 pulses/rev), one AS5600 encoder on each motor's rear shaft, one home switch, one MG996R pick servo.
- Slide: GT2 20-tooth pulley = 40 mm per turn on both strings.

## Wiring — identical on both boards

| Function | Board label (GPIO) | Notes |
|---|---|---|
| Slide driver STEP / DIR / EN | D32 / D33 / D14 | EN is active LOW; the firmware holds it HIGH (off) at boot |
| Press driver STEP / DIR / EN | D18 / D19 / D23 | |
| Slide AS5600 SDA / SCL | RX2 (16) / TX2 (17) | I²C bus 1 · AS5600 VCC to **3V3**, GND, AS5600 DIR pin to GND |
| Press AS5600 SDA / SCL | D21 / D22 | I²C bus 0 · AS5600 VCC to **3V3**, GND, AS5600 DIR pin to GND |
| Home switch | D13 and GND | switch COM and NO contacts; pressed = LOW (internal pull-up) |
| Pick servo signal | D26 | servo + and − from the separate 5–6 V supply |
| **String ID jumper** | D4 | string 1: leave open · string 2: wire D4 to GND |
| **Sync wire** | D25 | see below |

Do not use: TX0/RX0 (the USB link), D0, D2, D5, D12, D15 (they decide how the ESP32 boots), VP/VN/D34/D35 (inputs only).

### Between the two boards

```
String 1 board D25 ──[ 1 kΩ ]────────── D25 String 2 board
String 1 board GND ──────────────────── GND String 2 board
```

String 1 sends the start pulse, string 2 listens. The 1 kΩ resistor protects both pins if a board is unpowered or both boards are accidentally jumpered as string 1.

### Power and ground

- One 24 V supply for all four TMC2209 drivers (VM, with their capacitor), driver logic VIO from each board's 3V3.
- Both ESP32s powered **only from USB**. Leave VIN unconnected (some clone boards have no diode between VIN and USB).
- Servos on their own 5–6 V supply, at least 3 A for two MG996R.
- **All grounds joined:** both ESP32 GNDs, driver logic GND, 24 V GND, servo supply GND.
- Emergency stop: your physical power-off switch on the 24 V line.

## Uploading (each board separately, same file)

1. Arduino IDE 2 → open `firmware/guitar_robot3/guitar_robot3.ino`. Board: **ESP32 Dev Module**.
2. Tools → **Erase All Flash Before Sketch Upload → Disabled** (otherwise the upload wipes the board's saved frets, press depth and speeds).
3. Tools → Port → the first board's COM port → Upload. Then pick the other board's port → Upload again.

Libraries as for the one-string version (the locally modified FastAccelStepper 2.0.1, see `DEPENDENCIES.json`).

The board that already runs your one-string guitar keeps all its saved settings (same storage names), so as string 1 it needs no new setup. String 2's board starts empty: Home, save frets, Wind/Unwind + Set neutral, Save press depth and touch depth, then run the speed test on it.

## Using it

1. Plug both USB cables into the laptop (or a hub). Open `web/guitar_control.html` in Chrome or Edge.
2. Press **Connect a board**, pick a COM port; press it again for the other port. Each board reports its string, so the order does not matter.
3. **String 1 / String 2** buttons choose which string the Slide, Press, Pick and Settings pages control. STOP and All motors on/off act on both.
4. Settings → **Sync wire test**: string 2 should report string 1's pulse.
5. Song page → pick a song → Play.
   - A song with notes on one string just plays on that string.
   - A song with notes on both strings: the page asks each board for its fastest tempo and plays at the slower one (no added gaps). Both boards get their first note ready, then string 1 pulses D25 and both beat clocks start 300 ms after that same edge.
   - If one string stops (encoder, missed beat, cable), the page stops the other.
   - Keep the page open and in front: the page sends a heartbeat every 150 ms, and a board stops its song after 0.5 s without one.

## Songs (in the firmware, `songs.h`)

Each song has one part per string; a part may start after a rest (`PART_AFTER(notes, beats)`). For now:

| # | Song | String 1 | String 2 |
|---|---|---|---|
| 1 | Happy Birthday | one-string melody | — |
| 2 | Twinkle Twinkle Little Star | one-string melody | — |
| 3 | Dream On | not written yet | — |
| 4 | Jingle Bells (chorus) | one-string melody | — |
| 5 | Sync test | open string on beats 0 2 4 6 8 | open string on beats 1 3 5 7 8 |

Two-string arrangements of the four songs come when the references arrive.

## Commands added to the one-string firmware

`ARM n bpm` (prepare a synced song, then wait), `GO` (string 1 only: send the start pulse), `SYNCTEST` (string 1 only: one pulse), `STRING` (which string this board is), `HB` (heartbeat, no reply). `SONGS` rows are now `G n|name|frets this string uses|notes string 1|notes string 2`; the boot banner `B {...}` includes `"string"`.

## Status

Syntax-checked only (native g++ `-fsyntax-only` and `node --check`). Not built for the ESP32 and not tested on hardware. The `tests/` folder is the one-string harness, used here only for the syntax check; its checks were not updated for two strings.
