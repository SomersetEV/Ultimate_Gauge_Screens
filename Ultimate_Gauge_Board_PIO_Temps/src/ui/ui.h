#pragma once

/* Temps screen UI: motor/inverter/battery temps, heater power, cell voltages.
 * Hand-written LVGL in three switchable styles (see gauge_style.h).
 * Every setter skips work when the value hasn't changed, so calling them on
 * every CAN frame only redraws on real changes. */

#include <lvgl.h>
#include <stdint.h>
#include "gauge_style.h"

#ifdef __cplusplus
extern "C" {
#endif

LV_FONT_DECLARE(ui_font_land_rover);

/* Pass this to a setter to show "--" instead of a number */
#define UI_NO_DATA  INT32_MIN

void    ui_init(uint8_t style);      /* builds and loads the screen in this style */
void    ui_set_style(uint8_t style); /* rebuilds in another style; ignores bad numbers */
uint8_t ui_get_style(void);

void ui_set_motor_temp(int32_t c);
void ui_set_inverter_temp(int32_t c);
void ui_set_battery_temp(int32_t c);
/* Ends of a temperature's dial or bars in the current style, for the startup
 * sweep. False if the style only shows it as a number. */
typedef enum { UI_TEMP_MOTOR, UI_TEMP_INVERTER, UI_TEMP_BATTERY, UI_TEMP_COUNT } ui_temp_t;
bool ui_temp_range(ui_temp_t temp, int32_t *min, int32_t *max);

void ui_set_heater_w(int32_t w);     /* heater row hidden when w <= 0 */
void ui_set_cell_high_mv(int32_t mv);
void ui_set_cell_low_mv(int32_t mv);

#ifdef __cplusplus
}
#endif
