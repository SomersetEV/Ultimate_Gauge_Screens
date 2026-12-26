/* Classic style: three small C-H temperature dials, each with its number,
 * and a plaque holding the heater and cell voltage rows. */

#include "ui_styles.h"

#define DIAL_R      50
#define DIAL_A0     200
#define DIAL_SWEEP  140
#define PLAQUE_Y    252
#define ROW_PITCH   42

typedef struct {
    int32_t     cx, cy, min, max;
    const char *title;
    gs_needle_t needle;
    lv_obj_t   *value;
} dial_t;

static dial_t s_dials[3] = {
    { 118, 170, 0,   120, "MOTOR" },
    { 240, 140, 0,   100, "INVERTER" },
    { 362, 170, -10, 60,  "BATTERY" },
};

/* Plaque rows: heater, cell high, cell low (model fields 3..5) */
typedef struct {
    lv_obj_t   *box;     /* row container, moved when the heater shows/hides */
    lv_obj_t   *value;
    const char *title;
    const char *fmt;
} prow_t;

static prow_t s_prows[3] = {
    { NULL, NULL, "HEATER",    "%ld W"  },
    { NULL, NULL, "CELL HIGH", "%ld mV" },
    { NULL, NULL, "CELL LOW",  "%ld mV" },
};

static lv_obj_t *s_plaque;
static int       s_heater_shown;

static void create_dial(lv_obj_t *scr, dial_t *d) {
    gs_cl_scale(scr, d->cx, d->cy, DIAL_R, DIAL_A0, DIAL_SWEEP, d->min, d->max, 5, 2, NULL, NULL);
    gs_arc_band(scr, d->cx, d->cy, DIAL_R + 6, 5, DIAL_A0 + DIAL_SWEEP * 4 / 5, DIAL_A0 + DIAL_SWEEP, GS_CL_RED);
    /* C and H at the ends of the 200-340 degree sweep */
    gs_label(scr, d->cx - 74, d->cy - 30, 20, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_CREAM, "C");
    gs_label(scr, d->cx + 54, d->cy - 30, 20, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_RED, "H");
    d->value = gs_label(scr, d->cx - 60, d->cy + 12, 120, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_26, GS_CL_CREAM, "");
    lv_obj_t *t = gs_label(scr, d->cx - 60, d->cy + 44, 120, LV_TEXT_ALIGN_CENTER, &lv_font_montserrat_14, GS_CL_CREAM, d->title);
    lv_obj_set_style_text_letter_space(t, 2, LV_PART_MAIN);
    gs_needle_create(&d->needle, scr, d->cx, d->cy, 44, 3, 6, DIAL_A0, DIAL_SWEEP, d->min, d->max);
}

static void create_prow(lv_obj_t *parent, prow_t *r) {
    r->box = lv_obj_create(parent);
    lv_obj_remove_style_all(r->box);
    lv_obj_remove_flag(r->box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(r->box, 280, ROW_PITCH);
    lv_obj_t *t = gs_label(r->box, 16, 12, 120, LV_TEXT_ALIGN_LEFT, &lv_font_montserrat_14, GS_CL_CREAM, r->title);
    lv_obj_set_style_text_letter_space(t, 2, LV_PART_MAIN);
    r->value = gs_label(r->box, 100, 0, 164, LV_TEXT_ALIGN_RIGHT, &ui_font_land_rover, GS_CL_CREAM, "");
}

/* Stack the visible rows and size the plaque around them */
static void layout(bool heater) {
    int n = 0;
    for (int i = 0; i < 3; i++) {
        bool show = (i != 0) || heater;
        if (show) {
            lv_obj_remove_flag(s_prows[i].box, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_pos(s_prows[i].box, 100, PLAQUE_Y + 10 + n * ROW_PITCH);
            n++;
        } else {
            lv_obj_add_flag(s_prows[i].box, LV_OBJ_FLAG_HIDDEN);
        }
    }
    lv_obj_set_height(s_plaque, 20 + n * ROW_PITCH);
}

static void build(lv_obj_t *scr) {
    gs_cl_face(scr);
    for (int i = 0; i < 3; i++) create_dial(scr, &s_dials[i]);

    s_plaque = gs_box(scr, 100, PLAQUE_Y, 280, 20, 0, 6);
    lv_obj_set_style_bg_opa(s_plaque, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(s_plaque, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_plaque, lv_color_hex(GS_CL_CREAM), LV_PART_MAIN);
    lv_obj_set_style_border_opa(s_plaque, LV_OPA_COVER, LV_PART_MAIN);
    for (int i = 0; i < 3; i++) create_prow(scr, &s_prows[i]);
    s_heater_shown = -1;
}

static void update(const ui_model_t *m, uint32_t dirty) {
    for (int i = 0; i < 3; i++) {
        if (!(dirty & UI_DIRTY(UI_F_MOTOR + i))) continue;
        dial_t *d = &s_dials[i];
        int32_t v = m->v[UI_F_MOTOR + i];
        if (v == UI_NO_DATA) {
            gs_needle_set(&d->needle, d->min);
            lv_label_set_text(d->value, "--");
        } else {
            gs_needle_set(&d->needle, v);
            lv_label_set_text_fmt(d->value, "%ld\xC2\xB0" "C", (long)v);   /* degree sign */
        }
    }

    if (dirty & UI_DIRTY(UI_F_HEATER)) {
        int32_t w = m->v[UI_F_HEATER];
        int show = w > 0;
        if (show) lv_label_set_text_fmt(s_prows[0].value, s_prows[0].fmt, (long)w);
        if (show != s_heater_shown) {
            s_heater_shown = show;
            layout(show);
        }
    }

    for (int i = 1; i < 3; i++) {
        if (!(dirty & UI_DIRTY(UI_F_HEATER + i))) continue;
        int32_t v = m->v[UI_F_HEATER + i];
        if (v == UI_NO_DATA) lv_label_set_text(s_prows[i].value, "--");
        else                 lv_label_set_text_fmt(s_prows[i].value, s_prows[i].fmt, (long)v);
    }
}

static void reset(void) {
    for (int i = 0; i < 3; i++) {
        s_dials[i].value = NULL;
        s_prows[i].box = s_prows[i].value = NULL;
    }
    s_plaque = NULL;
}

static void temp_range(ui_temp_t temp, int32_t *min, int32_t *max) {
    *min = s_dials[temp].min;
    *max = s_dials[temp].max;
}

const ui_style_ops_t ui_style_classic = { build, update, reset, temp_range };
