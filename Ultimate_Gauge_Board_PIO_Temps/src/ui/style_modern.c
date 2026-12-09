/* Modern style: the original look. "Name ........ value" rows. */

#include "ui_styles.h"

/* One row: name left, value right-aligned in 300 px */
typedef struct {
    lv_obj_t   *name;
    lv_obj_t   *value;
    int32_t     y;
    const char *label;
    const char *fmt;
} row_t;

static row_t s_rows[UI_F_COUNT] = {
    [UI_F_MOTOR]     = { NULL, NULL, 76,  "Motor",     "%ldC"  },
    [UI_F_INVERTER]  = { NULL, NULL, 114, "Inverter",  "%ldC"  },
    [UI_F_BATTERY]   = { NULL, NULL, 152, "Battery",   "%ldC"  },
    [UI_F_HEATER]    = { NULL, NULL, 222, "Heater",    "%ldW"  },
    [UI_F_CELL_HIGH] = { NULL, NULL, 292, "Cell High", "%ldmV" },
    [UI_F_CELL_LOW]  = { NULL, NULL, 352, "Cell Low",  "%ldmV" },
};

static void create_row(lv_obj_t *parent, row_t *row) {
    row->name = lv_label_create(parent);
    lv_obj_set_pos(row->name, 90, row->y);
    lv_obj_set_style_text_font(row->name, &ui_font_land_rover, LV_PART_MAIN);
    lv_label_set_text(row->name, row->label);

    row->value = lv_label_create(parent);
    lv_obj_set_pos(row->value, 90, row->y);
    lv_obj_set_size(row->value, 300, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(row->value, &ui_font_land_rover, LV_PART_MAIN);
    lv_obj_set_style_text_align(row->value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
}

static void build(lv_obj_t *scr) {
    for (int f = 0; f < UI_F_COUNT; f++) create_row(scr, &s_rows[f]);
}

static void update(const ui_model_t *m, uint32_t dirty) {
    for (int f = 0; f < UI_F_COUNT; f++) {
        if (!(dirty & UI_DIRTY(f))) continue;
        row_t *row = &s_rows[f];
        int32_t v = m->v[f];

        if (f == UI_F_HEATER) {
            /* Heater row hidden until power > 0 */
            bool show = v > 0;
            if (show) lv_label_set_text_fmt(row->value, row->fmt, (long)v);
            if (show) {
                lv_obj_remove_flag(row->name,  LV_OBJ_FLAG_HIDDEN);
                lv_obj_remove_flag(row->value, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(row->name,  LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(row->value, LV_OBJ_FLAG_HIDDEN);
            }
            continue;
        }

        if (v == UI_NO_DATA) lv_label_set_text(row->value, "--");
        else                 lv_label_set_text_fmt(row->value, row->fmt, (long)v);
    }
}

static void reset(void) {
    for (int f = 0; f < UI_F_COUNT; f++) s_rows[f].name = s_rows[f].value = NULL;
}

const ui_style_ops_t ui_style_modern = { build, update, reset };
