/* Classic style: a fuel-gauge sweep from E to F with a red reserve band.
 * The needle gives the look; the window keeps the exact percentage. */

#include "ui_styles.h"

#define PIVOT_Y   330
#define A0        210
#define SWEEP     120

static const char *s_marks[] = { "E", "1/4", "1/2", "3/4", "F", NULL };

static gs_needle_t s_needle;
static lv_obj_t   *s_pct, *s_volts;

static void build(lv_obj_t *scr) {
    gs_cl_face(scr);

    /* Reserve band, 0-20 % */
    gs_arc_band(scr, 240, PIVOT_Y, 198, 8, A0, A0 + gs_map(20, 0, 100, SWEEP), GS_CL_RED);
    gs_cl_scale(scr, 240, PIVOT_Y, 190, A0, SWEEP, 0, 100, 9, 2, s_marks, &lv_font_montserrat_26);

    lv_obj_t *t = gs_label(scr, 0, 268, 480, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_CREAM, "BATTERY");
    lv_obj_set_style_text_letter_space(t, 3, LV_PART_MAIN);

    s_pct   = gs_cl_window(scr, 170, 358, 140, 46, &ui_font_land_rover);
    s_volts = gs_label(scr, 0, 410, 480, LV_TEXT_ALIGN_CENTER, &ui_font_land_rover, GS_CL_CREAM, "");

    gs_needle_create(&s_needle, scr, 240, PIVOT_Y, 182, 6, 13, A0, SWEEP, 0, 100);
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & UI_DIRTY_SOC) {
        if (m->soc == UI_NO_DATA) {
            gs_needle_set(&s_needle, 0);
            lv_label_set_text(s_pct, "--%");
        } else {
            gs_needle_set(&s_needle, m->soc);
            lv_label_set_text_fmt(s_pct, "%ld%%", (long)m->soc);
        }
    }
    if (dirty & UI_DIRTY_LOW) {
        lv_obj_set_style_text_color(s_pct, lv_color_hex(m->low ? GS_CL_LOWTXT : GS_CL_CREAM), LV_PART_MAIN);
    }
    if (dirty & UI_DIRTY_VOLT) {
        char buf[16];
        ui_format_volts(buf, sizeof(buf), m->decivolts);
        lv_label_set_text_fmt(s_volts, "%s V", buf);
    }
}

static void reset(void) {
    s_pct = s_volts = NULL;
}

const ui_style_ops_t ui_style_classic = { build, update, reset };
