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
- **Display styles:** every screen has three looks, cycled by a button on the light ECU (see below). Every style shows every value.

## Display styles

| # | Style | Look |
|---|-------|------|
| 0 | Modern | The original screens |
| 1 | Classic | Smiths / Series Land Rover: black face, cream numerals, chrome bezel, needles, plus a digital window that shows the exact number |
| 2 | LCARS | Black with coloured pills and segmented bars, in the Antonio condensed font |

**Style button:** a push button wired to the light ECU's IN3 input. The light ECU already reports IN3 in its status frame `0x310` (every 50 ms by default): byte 0 is the digital input mask, and IN3 is bit 2. Each press moves every screen to the next style, Modern → Classic → LCARS → Modern. The screens count 0 → 1 changes of that bit, ignore a second press within 250 ms (the light ECU doesn't debounce its inputs), and don't count a button that is already held at power-up. The settings are `GS_STYLE_BTN_*` in `shared/GaugeStyle/src/gauge_style.h`. The P4 speedo reads the same bit, through `UI_STYLE_BTN_*` in its `ui_style.h`.

Because each press is a step rather than a style number, the screens stay in step only while they all see every press. A screen that was unpowered or unplugged during a press stays one style off from the others. Pressing the button doesn't fix that, since every screen steps together. Power-cycling doesn't either, because each screen restores its own saved style. This shouldn't happen when all the screens power up together on the same bus.

Each board saves the style in flash (NVS namespace `ui`, key `style`) only when it changes, and starts in that style at the next power-up.

**Bench testing:** set `DEBUG_STYLE_CYCLE` to 1 in `main.cpp` and the screen cycles through the styles every 5 s with no button. Nothing is saved while that is on.

**How it works:** `src/ui/ui.c` is a dispatcher. It keeps the latest values and passes only the changed ones to the active style. Each style is one file (`style_modern.c`, `style_classic.c`, `style_lcars.c`) with `build`, `update` and `reset` functions. A style change deletes the old screen before building the new one, so only one style's widgets are ever in memory. The setters in `ui.h` didn't change, so `main.cpp` decodes CAN the same way as before.

**Adding a style:**
1. Add an entry to the enum in `gauge_style.h`, before `GS_STYLE_COUNT`.
2. Copy one `style_*.c` per project and edit it. `update()` gets a dirty mask, so redraw only the fields that changed.
3. Add its ops table to `s_styles[]` in each project's `ui.c`.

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

`shared/GaugeStyle/` is a library the three projects share through `lib_extra_dirs = ../shared`. It holds the style numbers, the Classic and LCARS palettes, drawing helpers (bezel, scale, needle, pills, segment bar) and the Antonio Bold fonts. The fonts were made with `lv_font_conv` from the variable font instanced at weight 700. They contain only the characters the screens use, so regenerate them to add any others.

## Credits

The base project and board drivers are by Andy Valentine / [Garage Tinkering](https://github.com/garagetinkering/Ultimate_Gauge_Board_PIO). The upstream repository has no license, so this repository is kept private.

The Antonio font is by Vernon Adams and is used under the SIL Open Font License 1.1 (`shared/GaugeStyle/OFL-Antonio.txt`).
