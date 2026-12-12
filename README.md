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

- **CAN:** 500 kbps with 11-bit IDs, read only.
- **Sidelights:** 0x801 byte 0 bit 1 dims the backlight.
- **Startup:** the screen stays dark until 5.8 s, then the backlight fades in over 0.5 s. Power and SOC then run a full-scale needle sweep.
- **Charge mode:** a placeholder turns the screen off while charging. The CAN ID is still TBD; see `Process_ChargeMode` in `main.cpp`.
- **Display styles:** every screen has three looks, chosen from a phone or with a button on the light ECU (see below). Every style shows every value.

## Display styles

| # | Style | Look |
|---|-------|------|
| 0 | Modern | The original screens |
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

## Build and flash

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

`shared/GaugeStyle/` is a library the three projects share through `lib_extra_dirs = ../shared`. It holds the style numbers, the style frame and button rules, the Classic and LCARS palettes, drawing helpers (bezel, scale, needle, pills, segment bar) and the Antonio Bold fonts. The fonts were made with `lv_font_conv` from the variable font instanced at weight 700. They contain only the characters the screens use, so regenerate them to add any others.

## Credits

The base project and board drivers are by Andy Valentine / [Garage Tinkering](https://github.com/garagetinkering/Ultimate_Gauge_Board_PIO). The upstream repository has no license, so this repository is kept private.

The Antonio font is by Vernon Adams and is used under the SIL Open Font License 1.1 (`shared/GaugeStyle/OFL-Antonio.txt`).
