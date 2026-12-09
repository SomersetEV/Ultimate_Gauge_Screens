/* LCARS style: big percentage, a 10-block bar and a VOLTS row.
 * Red number, bar and banner when the charge is low. */

#include "ui_styles.h"

static lv_obj_t   *s_pct, *s_volts, *s_banner, *s_banner_txt;
static gs_segbar_t s_bar;

static void build(lv_obj_t *scr) {
    gs_lc_header(scr, "ENERGY", "0355");
    s_pct = gs_label(scr, 0, 112, 480, LV_TEXT_ALIGN_CENTER, &ui_font_antonio_110, GS_LC_PEACH, "");
    gs_segbar_create(&s_bar, scr, 70, 236, 340, 40, 10, 5);

    gs_lc_pill(scr, 80, 300, 130, 44, GS_LC_LILAC, true, false);
    gs_label(scr, 80, 311, 122, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_22, 0x000000, "VOLTS");
    s_volts = gs_label(scr, 220, 291, 180, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_60, GS_LC_PEACH, "");

    s_banner = gs_lc_pill(scr, 150, 368, 180, 28, GS_LC_BLUE, true, true);
    s_banner_txt = gs_label(scr, 150, 371, 180, LV_TEXT_ALIGN_CENTER, &ui_font_antonio_22, 0x000000, "");
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & (UI_DIRTY_SOC | UI_DIRTY_LOW)) {
        uint32_t c = m->low ? GS_LC_RED : GS_LC_ORANGE;
        if (m->soc == UI_NO_DATA) {
            lv_label_set_text(s_pct, "--%");
            gs_segbar_set(&s_bar, 0, 0, c, NULL);
        } else {
            lv_label_set_text_fmt(s_pct, "%ld%%", (long)m->soc);
            gs_segbar_set(&s_bar, 0, gs_map(m->soc + 5, 0, 100, 10), c, NULL);
        }
    }
    if (dirty & UI_DIRTY_LOW) {
        lv_obj_set_style_text_color(s_pct, lv_color_hex(m->low ? GS_LC_RED : GS_LC_PEACH), LV_PART_MAIN);
        lv_obj_set_style_bg_color(s_banner, lv_color_hex(m->low ? GS_LC_RED : GS_LC_BLUE), LV_PART_MAIN);
        lv_label_set_text(s_banner_txt, m->low ? "LOW CHARGE" : "STATE OF CHARGE");
    }
    if (dirty & UI_DIRTY_VOLT) {
        char buf[16];
        ui_format_volts(buf, sizeof(buf), m->decivolts);
        lv_label_set_text(s_volts, buf);
    }
}

static void reset(void) {
    s_pct = s_volts = s_banner = s_banner_txt = NULL;
}

const ui_style_ops_t ui_style_lcars = { build, update, reset };
