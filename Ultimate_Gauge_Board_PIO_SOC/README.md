# SOC gauge

Built on Garage Tinkering's [Ultimate_Gauge_Board_PIO](https://github.com/garagetinkering/Ultimate_Gauge_Board_PIO).

Firmware for the Garage Tinkering Ultimate Gauge Board (ESP32-S3, 2.1" 480x480 ST7701 display), built with PlatformIO, Arduino and LVGL 9.3.

Shows battery state of charge, with the 12 V system voltage underneath. In the Modern style it is a ring of white bars with an orange leading bar, all red below 20%.

## CAN (500 kbps, 11-bit IDs)

| ID | Data | Shown as |
|----|------|----------|
| 0x355 | bytes 0-1, uint16 LE, % | State of charge, % |
| 0x802 | bytes 0-1, uint16 LE, mV | "NN.Nv" |
| 0x801 | byte 0 bit 1 = sidelights | Dims the backlight |

## Startup

The screen stays dark until the speedo starts its sweep (or 5.8 s with no speedo), then the backlight fades in over 0.3 s. The state of charge sweeps 0 to 100 to 0% and lands on the live SOC.

## Code layout

- `src/main.cpp`: CAN task, decoding, backlight, startup sweep.
- `src/ui/ui.c` / `ui.h`: the LVGL screen, written by hand. The setters only redraw when a value changes.
- `src/ui/ui_font_*.c`, `ui_image_logo.c`: assets generated with the LVGL converters.
- `lib/`: board drivers (display, LVGL glue, CAN, I2C, TCA9554 IO expander).

Set `DEBUG_CAN` to 1 in `main.cpp` to print decoded values to Serial.
