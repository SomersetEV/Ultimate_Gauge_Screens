#pragma once

/* SOC gauge UI: state of charge, low warning and system voltage.
 * Hand-written LVGL in three switchable styles (see gauge_style.h).
 * Every setter skips work when the value hasn't changed, so calling them on
 * every CAN frame only redraws on real changes. */

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>
#include "gauge_style.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(ui_font_land_rover);
LV_FONT_DECLARE(ui_font_landroverlarger);
LV_IMAGE_DECLARE(img_logo);

/* Pass these to show "no data" instead of a number */
#define UI_NO_DATA     INT32_MIN
#define UI_NO_VOLTAGE  (-1.0f)

void    ui_init(uint8_t style);      /* builds and loads the screen in this style */
void    ui_set_style(uint8_t style); /* rebuilds in another style; ignores bad numbers */
uint8_t ui_get_style(void);

void ui_set_soc(int32_t percent);   /* UI_NO_DATA -> "--%" */
void ui_set_soc_low(bool low);      /* red warning when true */
void ui_set_voltage(float volts);   /* UI_NO_VOLTAGE -> "--.-" */

#ifdef __cplusplus
}
#endif
