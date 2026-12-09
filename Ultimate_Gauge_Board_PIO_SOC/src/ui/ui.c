/* UI dispatcher: keeps the latest values and hands them to the active style.
 * A style change builds a fresh screen, so only one style's widgets exist
 * at a time. */

#include "ui_styles.h"
#include <stdio.h>

static ui_model_t s_model = { UI_NO_DATA, false, -1 };

static const ui_style_ops_t *const s_styles[GS_STYLE_COUNT] = {
    &ui_style_modern, &ui_style_classic, &ui_style_lcars,
};

static int       s_style = -1;
static lv_obj_t *s_scr   = NULL;

void ui_format_volts(char *buf, size_t len, int32_t decivolts) {
    if (decivolts < 0) snprintf(buf, len, "--.-");
    else               snprintf(buf, len, "%ld.%ld", (long)(decivolts / 10), (long)(decivolts % 10));
}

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

void ui_set_soc(int32_t percent) {
    if (percent == s_model.soc) return;
    s_model.soc = percent;
    s_styles[s_style]->update(&s_model, UI_DIRTY_SOC);
}

void ui_set_soc_low(bool low) {
    if (low == s_model.low) return;
    s_model.low = low;
    s_styles[s_style]->update(&s_model, UI_DIRTY_LOW);
}

void ui_set_voltage(float volts) {
    /* Compare in 0.1 V steps so float noise doesn't trigger redraws */
    int32_t dv = (volts < 0.0f) ? -1 : (int32_t)(volts * 10.0f + 0.5f);
    if (dv == s_model.decivolts) return;
    s_model.decivolts = dv;
    s_styles[s_style]->update(&s_model, UI_DIRTY_VOLT);
}
