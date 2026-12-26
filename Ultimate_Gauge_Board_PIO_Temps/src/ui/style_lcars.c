/* LCARS style: one pill row per value. Orange = temps, blue = heater,
 * lilac = cells. The heater row is hidden at 0 W and the rows close up. */

#include "ui_styles.h"

#define ROW_Y      100
#define ROW_PITCH  47

typedef struct {
    lv_obj_t   *box;     /* row container, moved when the heater shows/hides */
    lv_obj_t   *value;
    const char *title;
    const char *fmt;
    uint32_t    color;
} row_t;

static row_t s_rows[UI_F_COUNT] = {
    [UI_F_MOTOR]     = { NULL, NULL, "MOTOR",     "%ld\xC2\xB0" "C", GS_LC_ORANGE },
    [UI_F_INVERTER]  = { NULL, NULL, "INVERTER",  "%ld\xC2\xB0" "C", GS_LC_ORANGE },
    [UI_F_BATTERY]   = { NULL, NULL, "BATTERY",   "%ld\xC2\xB0" "C", GS_LC_ORANGE },
    [UI_F_HEATER]    = { NULL, NULL, "HEATER",    "%ld W",           GS_LC_SKY    },
    [UI_F_CELL_HIGH] = { NULL, NULL, "CELL HIGH", "%ld mV",          GS_LC_LILAC  },
    [UI_F_CELL_LOW]  = { NULL, NULL, "CELL LOW",  "%ld mV",          GS_LC_LILAC  },
};

static int s_heater_shown;

static void create_row(lv_obj_t *scr, row_t *r) {
    r->box = lv_obj_create(scr);
    lv_obj_remove_style_all(r->box);
    lv_obj_remove_flag(r->box, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(r->box, 480, 40);
    gs_lc_pill(r->box, 70, 0, 152, 38, r->color, true, false);
    gs_label(r->box, 70, 8, 144, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_22, 0x000000, r->title);
    r->value = gs_label(r->box, 230, 0, 180, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_36, GS_LC_PEACH, "");
}

static void layout(bool heater) {
    int n = 0;
    for (int f = 0; f < UI_F_COUNT; f++) {
        if (f == UI_F_HEATER && !heater) {
            lv_obj_add_flag(s_rows[f].box, LV_OBJ_FLAG_HIDDEN);
            continue;
        }
        lv_obj_remove_flag(s_rows[f].box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(s_rows[f].box, 0, ROW_Y + n * ROW_PITCH);
        n++;
    }
}

static void build(lv_obj_t *scr) {
    gs_lc_header(scr, "THERMAL", "0373");
    for (int f = 0; f < UI_F_COUNT; f++) create_row(scr, &s_rows[f]);
    s_heater_shown = -1;
}

static void update(const ui_model_t *m, uint32_t dirty) {
    for (int f = 0; f < UI_F_COUNT; f++) {
        if (!(dirty & UI_DIRTY(f))) continue;
        row_t *r = &s_rows[f];
        int32_t v = m->v[f];

        if (f == UI_F_HEATER) {
            int show = v > 0;
            if (show) lv_label_set_text_fmt(r->value, r->fmt, (long)v);
            if (show != s_heater_shown) {
                s_heater_shown = show;
                layout(show);
            }
            continue;
        }

        if (v == UI_NO_DATA) lv_label_set_text(r->value, "--");
        else                 lv_label_set_text_fmt(r->value, r->fmt, (long)v);
    }
}

static void reset(void) {
    for (int f = 0; f < UI_F_COUNT; f++) s_rows[f].box = s_rows[f].value = NULL;
}

const ui_style_ops_t ui_style_lcars = { build, update, reset, NULL };
