/* UI dispatcher: keeps the latest values and hands them to the active style.
 * A style change builds a fresh screen, so only one style's widgets exist
 * at a time. */

#include "ui_styles.h"

static ui_model_t s_model = { UI_AMPS_MIN, UI_KW_MIN, UI_KW_MIN * 10, false };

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

void ui_set_amps(int32_t amps) {
    if (amps == s_model.amps) return;
    s_model.amps = amps;
    s_styles[s_style]->update(&s_model, UI_DIRTY_AMPS);
}

void ui_set_kw(int32_t kw) { ui_set_kw_tenths(kw * 10); }

void ui_set_kw_tenths(int32_t tenths) {
    if (tenths == s_model.kw_tenths) return;
    bool shows = s_model.charging || tenths / 10 != s_model.kw;
    s_model.kw_tenths = tenths;
    s_model.kw        = tenths / 10;
    if (shows) s_styles[s_style]->update(&s_model, UI_DIRTY_KW);
}

void ui_kw_text(const ui_model_t *m, char *buf, size_t len) {
    if (!m->charging) {
        lv_snprintf(buf, len, "%ld", (long)m->kw);
        return;
    }
    long t = m->kw_tenths < 0 ? -(long)m->kw_tenths : (long)m->kw_tenths;
    lv_snprintf(buf, len, "%s%ld.%ld", m->kw_tenths < 0 ? "-" : "", t / 10, t % 10);
}

void ui_set_charging(bool charging) {
    if (charging == s_model.charging) return;
    s_model.charging = charging;
    s_styles[s_style]->update(&s_model, UI_DIRTY_CHARGE);
}
