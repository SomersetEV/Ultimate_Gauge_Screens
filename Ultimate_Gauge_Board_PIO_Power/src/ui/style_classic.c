/* Classic style: a centre-zero ammeter with a kW sub-dial.
 * The needles give the look; the windows keep the exact numbers. */

#include "ui_styles.h"

#define AMPS_A0     135
#define AMPS_SWEEP  270
#define KW_CY       372
#define CHARGE_BLUE 0x3d6d96

static gs_needle_t s_amps_needle, s_kw_needle;
static lv_obj_t   *s_amps_txt, *s_kw_txt, *s_unit, *s_discharge, *s_charging;

static void build(lv_obj_t *scr) {
    gs_cl_face(scr);

    /* Charge side of the dial (below zero) */
    gs_arc_band(scr, 240, 240, 206, 6, AMPS_A0,
                AMPS_A0 + gs_map(0, UI_AMPS_MIN, UI_AMPS_MAX, AMPS_SWEEP), CHARGE_BLUE);
    /* 25 A ticks, labelled every 100 A */
    gs_cl_scale(scr, 240, 240, 200, AMPS_A0, AMPS_SWEEP, UI_AMPS_MIN, UI_AMPS_MAX,
                25, 4, NULL, &lv_font_montserrat_26);

    lv_obj_t *t = gs_label(scr, 0, 178, 480, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_CREAM, "AMPERES");
    lv_obj_set_style_text_letter_space(t, 3, LV_PART_MAIN);
    s_unit = t;
    gs_label(scr, 110, 200, 120, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_BLUE, "- CHARGE");
    s_discharge = gs_label(scr, 250, 200, 120, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_CREAM, "DISCHARGE +");
    /* While plugged in. On the right, because the needle is then on the left. */
    s_charging = gs_label(scr, 240, 178, 160, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_26, GS_CL_BLUE, "CHARGING");

    /* kW sub-dial: upper half circle */
    gs_cl_scale(scr, 240, KW_CY, 54, 180, 180, UI_KW_MIN, UI_KW_MAX, 9, 4, NULL, NULL);
    gs_label(scr, 140, KW_CY + 4, 40, LV_TEXT_ALIGN_RIGHT, &lv_font_montserrat_14, GS_CL_CREAM, "-70");
    gs_label(scr, 300, KW_CY + 4, 40, LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_14, GS_CL_CREAM, "300");
    s_kw_txt = gs_label(scr, 0, KW_CY + 14, 480, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_26, GS_CL_CREAM, "");
    gs_needle_create(&s_kw_needle, scr, 240, KW_CY, 46, 3, 6, 180, 180, UI_KW_MIN, UI_KW_MAX);

    gs_needle_create(&s_amps_needle, scr, 240, 240, 188, 6, 13, AMPS_A0, AMPS_SWEEP,
                     UI_AMPS_MIN, UI_AMPS_MAX);

    /* The window goes over the main needle: the number must always be readable */
    s_amps_txt = gs_cl_window(scr, 170, 256, 140, 46, &ui_font_land_rover);
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & UI_DIRTY_AMPS) {
        gs_needle_set(&s_amps_needle, m->amps);
        lv_label_set_text_fmt(s_amps_txt, "%ld A", (long)m->amps);
    }
    if (dirty & (UI_DIRTY_KW | UI_DIRTY_CHARGE)) {
        char buf[16];
        gs_needle_set(&s_kw_needle, m->kw);
        ui_kw_text(m, buf, sizeof(buf));
        lv_label_set_text_fmt(s_kw_txt, "%s kW", buf);
    }
    if (dirty & UI_DIRTY_CHARGE) {
        lv_obj_set_flag(s_unit, LV_OBJ_FLAG_HIDDEN, m->charging);
        lv_obj_set_flag(s_discharge, LV_OBJ_FLAG_HIDDEN, m->charging);
        lv_obj_set_flag(s_charging, LV_OBJ_FLAG_HIDDEN, !m->charging);
    }
}

static void reset(void) {
    s_amps_txt = s_kw_txt = s_unit = s_discharge = s_charging = NULL;
}

const ui_style_ops_t ui_style_classic = { build, update, reset };
