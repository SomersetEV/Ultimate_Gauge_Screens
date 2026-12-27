# Ultimate Gauge Screens

Three screens for the **[Garage Tinkering](https://github.com/garagetinkering) Ultimate Gauge Board**: an ESP32-S3 with a 2.1" 480x480 round ST7701 display and a CAN transceiver.

> **Based on [garagetinkering/Ultimate_Gauge_Board_PIO](https://github.com/garagetinkering/Ultimate_Gauge_Board_PIO).**
> Each project here started from that PlatformIO base project. The board drivers in each `lib/` folder (display, LVGL glue, CAN, I2C, TCA9554 IO expander) come from it.

Each screen is a separate PlatformIO project and gets flashed to its own board.

## Screens

| Screen | Shows | CAN IDs |
|--------|-------|---------|
| [Power](Ultimate_Gauge_Board_PIO_Power/README.md) | Battery current (A) and power (kW) arcs from an ISA shunt. Blue below zero, green above | 0x521, 0x526 |
| [SOC](Ultimate_Gauge_Board_PIO_SOC/README.md) | State-of-charge arc (red below 20%) and system voltage | 0x355, 0x802 |
| [Temps](Ultimate_Gauge_Board_PIO_Temps/README.md) | Motor, inverter and battery temps, heater power, and high/low cell voltages | 0x126, 0x373, 0x802 |

Each project's README lists the exact bytes and scaling it decodes.

## Shared behaviour

- **CAN:** 500 kbps with 11-bit IDs, except `0x802`, which is an extended (29-bit) frame. The screens only listen, except for replies during a firmware update (`0x7F8`-`0x7FA`).
- **Sidelights:** 0x801 byte 0 bit 1 dims the backlight.
- **Startup:** the screen stays dark until the speedo's first style frame, which the speedo sends as its own sweep begins. The backlight then fades in over 0.3 s, and the gauges sweep full scale in step with the speedo. (Temps in the LCARS style has no dials or bars, so it stays still.) With no speedo, they start by themselves at 5.8 s. The times are in `gs_style_input.h`.
- **Charge mode:** Temps goes dark while the charge port reports charging (`0x357` byte 3 = 3 or 4), and so does the speedo. SOC and Power stay lit, and Power says CHARGING.
- **Display styles:** every screen has three looks, chosen from a phone or with a button on the light ECU (see below). Every style shows every value.

## Display styles

| # | Style | Look |
|---|-------|------|
| 0 | Modern | Near-black face with a ring of chunky white bars led by an orange one, and big Saira numerals. Regen is green, low battery is red |
| 1 | Classic | Smiths / Series Land Rover: black face, cream numerals, chrome bezel, needles, plus a digital window that shows the exact number |
| 2 | LCARS | Black with coloured pills and segmented bars, in the Antonio condensed font |

**The speedo is in charge of the style.** It can be changed from the phone app, which connects to the P4 speedo over BLE, or with the style button. The speedo then sends the style number in byte 0 of CAN frame `0x7F3` (500 kbps, 11-bit ID, 1 byte), on each change and once a second. The gauges show that number, so a gauge that was unplugged during a change is right again within a second. Numbers they don't know are ignored.

**Style button:** a push button wired to the light ECU's IN3 input. The light ECU already reports IN3 in its status frame `0x310` (every 50 ms by default): byte 0 is the digital input mask, and IN3 is bit 2. Each press means next style, Modern → Classic → LCARS → Modern. A second press within 250 ms is ignored (the light ECU doesn't debounce its inputs), and a button already held at power-up doesn't count.

**Without the speedo:** if no style frame arrives for 3 s, the gauges step on the button by themselves. A gauge that misses a press then stays out of step with the others until the speedo is back.

The rules and CAN numbers are in `shared/GaugeStyle/src/gs_style_input.h`, with a desktop test in `shared/GaugeStyle/test`. The speedo has its own copy of the numbers in its `ui_style.h`, so change both together.

Each board saves the style in flash (NVS namespace `ui`, key `style`) only when it changes, and starts in that style at the next power-up.

**Bench testing:** set `DEBUG_STYLE_CYCLE` to 1 in `main.cpp` and the screen cycles through the styles every 5 s with no button. Nothing is saved while that is on.

**How it works:** `src/ui/ui.c` is a dispatcher. It keeps the latest values and passes only the changed ones to the active style. Each style is one file (`style_modern.c`, `style_classic.c`, `style_lcars.c`) with `build`, `update` and `reset` functions. A style change deletes the old screen before building the new one, so only one style's widgets are ever in memory. The setters in `ui.h` didn't change, so `main.cpp` decodes CAN the same way as before.

**Adding a style:**
1. Add an entry to the enum in `gauge_style.h`, before `GS_STYLE_COUNT`.
2. Copy one `style_*.c` per project and edit it. `update()` gets a dirty mask, so redraw only the fields that changed.
3. Add its ops table to `s_styles[]` in each project's `ui.c`.
4. Add the same style to the P4 speedo, in the same position and with its name in `UI_STYLE_NAMES`. The phone app lists whatever the speedo reports.

Keep every value visible: the data matters more than the look.

## Updates from the phone

Once the screens have firmware with this feature, all four can be updated together from the phone app (`SomersetEV-Gauge-Styles`), with no cable. The phone sends one signed file to the speedo over BLE, and the speedo passes each gauge its part over CAN.

### Making an update file

1. Raise the version in `FW_MARKER` in the `main.cpp` (speedo: `main.c`) of each screen that changed, and build them.
2. Run this from the repo root. PlatformIO's Python has the package it needs:

```sh
~/.platformio/penv/Scripts/python tools/make_bundle.py make -o screens.sevfw
```

With no images named, it takes the three gauge builds, and the speedo's build if `ESP32P4speedo` is beside this repo. Name the images to update only some screens. It prints what went in.

3. Copy the file to the phone, park, and open **Update the screens** in the app.

**The signing key.** The speedo accepts only files signed with your key. Make it once with `make_bundle.py keygen`, which writes the private key to `~/.sevfw/signing_key.pem` and the public half to the speedo's `main/update/update_key.h`. Back up the private key and keep it out of git: without it, the speedo needs a USB cable to accept a new one.

### What happens

1. The speedo checks the signature and every hash, then starts by itself once the vehicle has been still, out of gear and not charging for 3 s.
2. Each gauge receives its image into PSRAM and checks it, with its progress on screen. Nothing has been written to flash yet. If anything goes wrong up to here, or the vehicle moves, goes into gear or starts charging, every screen stays as it was.
3. When all the gauges are ready they write flash together, go dark for about 20 seconds, and restart.
4. New firmware is on trial. A gauge keeps it once it has run for 10 s and has heard the speedo on CAN. If that takes over a minute, or it restarts first, it goes back to the old version.
5. The speedo updates itself last, in the same way.

A gauge needs the speedo on CAN to accept new firmware sent this way. Firmware flashed over USB isn't on trial, so a gauge on its own still works.

### CAN frames

| ID | Direction | Contents |
|----|-----------|----------|
| `0x7F4` | speedo to gauges | Commands: query, start, sync, apply, abort |
| `0x7F6` | speedo to the gauge receiving | 1 sequence byte and up to 7 data bytes, about 2 frames per ms |
| `0x7F8`, `0x7F9`, `0x7FA` | Power, SOC, Temps to speedo | Version and state, or the next byte wanted |

These IDs lose arbitration to everything else on the bus. They are described in `shared/GaugeUpdate/src/gu_protocol.h`.

### Code

`shared/GaugeUpdate/` holds the protocol (`gu_protocol`), the gauge's side (`gu_receiver`, and `gauge_update` for flash and CAN) and the speedo's side (`gu_sender`). **The speedo has its own copies of `gu_protocol` and `gu_sender` in `main/update/`: keep them identical.** Old and new versions have to understand each other during an update, so only add to the protocol.

Tests:

```sh
gcc -Wall -Wextra -Ishared/GaugeUpdate/src shared/GaugeUpdate/test/test_update.c shared/GaugeUpdate/src/gu_{protocol,receiver,sender}.c -o test_update && ./test_update
~/.platformio/penv/Scripts/python -m unittest discover tools
```

## Build and flash

The first firmware with updates from the phone has to be flashed over USB, as below. USB is also the way back if a screen can't be updated any other way.


You need [PlatformIO](https://platformio.org/), either the VS Code extension or the CLI. LVGL 9.3 is pulled in automatically through `lib_deps`.

Open one project folder in VS Code and use the PlatformIO Upload button, or run this from the repo root:

```sh
pio run -d Ultimate_Gauge_Board_PIO_Power -t upload
pio run -d Ultimate_Gauge_Board_PIO_SOC   -t upload
pio run -d Ultimate_Gauge_Board_PIO_Temps -t upload
```

## Code layout (per project)

- `src/main.cpp`: CAN task, decoding, backlight and startup animation.
- `src/ui/ui.c` / `ui.h`: the style dispatcher and the setters. The setters only redraw when a value changes.
- `src/ui/style_*.c`: one file per display style. `ui_styles.h` is private to them.
- `src/ui/ui_font_*.c`, `ui_image_logo.c`: assets generated with the LVGL converters.
- `lib/`: board drivers from the upstream base project.

`shared/GaugeStyle/` is a library the three projects share through `lib_extra_dirs = ../shared`. It holds the style numbers, the style frame and button rules, each style's palette, drawing helpers (bar ring, bezel, scale, needle, pills, segment bar) and the Antonio Bold and Saira Semi Condensed SemiBold fonts (`ui_font_terrain_*`). The fonts were made with `lv_font_conv`, Antonio from the variable font instanced at weight 700. They contain only the characters the screens use, so regenerate them to add any others: the command is at the top of each file.

## Credits

The base project and board drivers are by Andy Valentine / [Garage Tinkering](https://github.com/garagetinkering/Ultimate_Gauge_Board_PIO). The upstream repository has no license, so this repository is kept private.

The Antonio font is by Vernon Adams, and Saira Semi Condensed is by The Saira Project Authors. Both are used under the SIL Open Font License 1.1 (`shared/GaugeStyle/OFL-Antonio.txt` and `OFL-Saira.txt`).
