#pragma once

/* Power gauge UI: battery current (amps) and power (kW).
 * Hand-written LVGL in three switchable styles (see gauge_style.h).
 * Every setter skips work when the value hasn't changed, so calling them on
 * every CAN frame only redraws on real changes. */

#include <lvgl.h>
#include <stdbool.h>
#include <stdint.h>
#include "gauge_style.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(ui_font_land_rover);
LV_FONT_DECLARE(ui_font_landroverlarger);

#define UI_AMPS_MIN  (-200)
#define UI_AMPS_MAX  400
#define UI_KW_MIN    (-70)
#define UI_KW_MAX    300

void    ui_init(uint8_t style);      /* builds and loads the screen in this style */
void    ui_set_style(uint8_t style); /* rebuilds in another style; ignores bad numbers */
uint8_t ui_get_style(void);

void ui_set_amps(int32_t amps);
void ui_set_kw(int32_t kw);
void ui_set_kw_tenths(int32_t tenths);   /* the tenths show only while charging */
void ui_set_charging(bool charging);  /* plugged in and charging, not regen */

#ifdef __cplusplus
}
#endif
