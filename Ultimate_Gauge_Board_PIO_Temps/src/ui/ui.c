/* UI dispatcher: keeps the latest values and hands them to the active style.
 * A style change builds a fresh screen, so only one style's widgets exist
 * at a time. */

#include "ui_styles.h"

static ui_model_t s_model = { {
    UI_NO_DATA, UI_NO_DATA, UI_NO_DATA, 0, UI_NO_DATA, UI_NO_DATA,
} };

static const ui_style_ops_t *const s_styles[GS_STYLE_COUNT] = {
    &ui_style_modern, &ui_style_classic, &ui_style_lcars,
};

static int       s_style = -1;
static lv_obj_t *s_scr   = NULL;

void ui_init(uint8_t style) {
    lv_display_t *disp = lv_display_get_default();
    lv_theme_t *theme = lv_theme_default_init(disp, lv_palette_main(LV_PALETTE_BLUE),
                                              lv_palette_main(LV_PALETTE_RED), true, LV_FONT_DEFAULT);
    lv_display_set_theme(disp, theme);
    ui_set_style(style < GS_STYLE_COUNT ? style : GS_STYLE_MODERN);
}

void ui_set_style(uint8_t style) {
    if (style >= GS_STYLE_COUNT || (int)style == s_style) return;

    /* Load an empty screen and delete the old one before building, so the
     * two widget trees never share LVGL's memory pool. Nothing is drawn
     * until lv_timer_handler runs, after the build. */
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_size(scr, 480, 480);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, lv_color_black(), LV_PART_MAIN);
    lv_screen_load(scr);

    if (s_scr) {
        lv_obj_delete(s_scr);
        s_styles[s_style]->reset();
    }
    s_scr   = scr;
    s_style = style;

    s_styles[style]->build(scr);
    s_styles[style]->update(&s_model, UI_DIRTY_ALL);
}

uint8_t ui_get_style(void) { return (uint8_t)s_style; }

bool ui_temp_range(ui_temp_t temp, int32_t *min, int32_t *max) {
    if (!s_styles[s_style]->temp_range) return false;
    s_styles[s_style]->temp_range(temp, min, max);
    return true;
}

static void set_field(int f, int32_t value) {
    if (value == s_model.v[f]) return;
    s_model.v[f] = value;
    s_styles[s_style]->update(&s_model, UI_DIRTY(f));
}

void ui_set_motor_temp(int32_t c)     { set_field(UI_F_MOTOR, c); }
void ui_set_inverter_temp(int32_t c)  { set_field(UI_F_INVERTER, c); }
void ui_set_battery_temp(int32_t c)   { set_field(UI_F_BATTERY, c); }
void ui_set_heater_w(int32_t w)       { set_field(UI_F_HEATER, w > 0 ? w : 0); }
void ui_set_cell_high_mv(int32_t mv)  { set_field(UI_F_CELL_HIGH, mv); }
void ui_set_cell_low_mv(int32_t mv)   { set_field(UI_F_CELL_LOW, mv); }
