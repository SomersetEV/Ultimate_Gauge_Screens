/* Modern style: a short ring of bars for each temperature, white with an orange
 * leading bar, and rows underneath for the cells and the heater. The heater row
 * is hidden at 0 W. */

#include "ui_styles.h"

#define BARS  11

/* Full scale of each ring, in C. These only set how far the bars reach: they
 * are not limits, and nothing changes colour at them. */
#define MOTOR_FULL_C     150
#define INVERTER_FULL_C  100
#define BATTERY_FULL_C   60

typedef struct {
    gs_bars_t   ring;
    lv_obj_t   *value;
    const char *name;
    int32_t     a0, a1;   /* the ring fills from a0 to a1 */
    int32_t     full_c;
    int32_t     x, y;     /* centre and baseline of the number */
} temp_t;

static temp_t s_temps[] = {
    [UI_F_MOTOR]    = { .name = "MOTOR",    .a0 = -120, .a1 = -46, .full_c = MOTOR_FULL_C,    .x = 130, .y = 250 },
    [UI_F_INVERTER] = { .name = "INVERTER", .a0 = -37,  .a1 = 37,  .full_c = INVERTER_FULL_C, .x = 240, .y = 130 },
    [UI_F_BATTERY]  = { .name = "BATTERY",  .a0 = 120,  .a1 = 46,  .full_c = BATTERY_FULL_C,  .x = 350, .y = 250 },
};

static lv_obj_t *s_heater_name, *s_heater, *s_cell_high, *s_cell_low;

static lv_obj_t *create_row(lv_obj_t *scr, int32_t y, int32_t half_w, uint32_t color,
                            const char *name, lv_obj_t **name_label) {
    lv_obj_t *l = gs_md_text(scr, 240 - half_w, y, 130, LV_TEXT_ALIGN_LEFT, &ui_font_terrain_28, GS_MD_GREY, name);
    if (name_label) *name_label = l;
    return gs_md_text(scr, 240 + half_w, y, 140, LV_TEXT_ALIGN_RIGHT, &ui_font_terrain_34, color, "");
}

static void build(lv_obj_t *scr) {
    lv_obj_set_style_bg_color(scr, lv_color_hex(GS_MD_FACE), LV_PART_MAIN);
    for (int f = UI_F_MOTOR; f <= UI_F_BATTERY; f++) {
        temp_t *t = &s_temps[f];
        gs_bars_create(&t->ring, scr, t->a0, t->a1, BARS, -1);
        t->value = gs_md_text(scr, t->x + 5, t->y, 130, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_60, GS_MD_WHITE, "");
        gs_md_text(scr, t->x, t->y + 32, 130, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, t->name);
    }
    gs_md_rule(scr, 326, 252);
    s_cell_high = create_row(scr, 362, 126, GS_MD_WHITE,  "CELL HIGH", NULL);
    s_cell_low  = create_row(scr, 399, 126, GS_MD_WHITE,  "CELL LOW",  NULL);
    s_heater    = create_row(scr, 436, 122, GS_MD_ORANGE, "HEATER",    &s_heater_name);
}

static void temp_apply(temp_t *t, int32_t c) {
    if (c == UI_NO_DATA) {
        lv_label_set_text(t->value, "--");
        gs_bars_set(&t->ring, 0, 0, GS_MD_WHITE, GS_MD_ORANGE);
        return;
    }
    lv_label_set_text_fmt(t->value, "%ld\xC2\xB0", (long)c);
    int32_t k = gs_map(c + t->full_c / BARS / 2, 0, t->full_c, BARS);   /* nearest bar */
    gs_bars_set(&t->ring, 0, LV_MAX(k, 1), GS_MD_WHITE, GS_MD_ORANGE);
}

static void cell_apply(lv_obj_t *label, int32_t mv) {
    if (mv == UI_NO_DATA) lv_label_set_text(label, "--");
    else                  lv_label_set_text_fmt(label, "%ld mV", (long)mv);
}

static void heater_apply(int32_t w) {
    if (w > 0) {
        lv_label_set_text_fmt(s_heater, "%ld W", (long)w);
        lv_obj_remove_flag(s_heater, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_heater_name, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_heater, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_heater_name, LV_OBJ_FLAG_HIDDEN);
    }
}

static void update(const ui_model_t *m, uint32_t dirty) {
    for (int f = UI_F_MOTOR; f <= UI_F_BATTERY; f++) {
        if (dirty & UI_DIRTY(f)) temp_apply(&s_temps[f], m->v[f]);
    }
    if (dirty & UI_DIRTY(UI_F_HEATER))    heater_apply(m->v[UI_F_HEATER]);
    if (dirty & UI_DIRTY(UI_F_CELL_HIGH)) cell_apply(s_cell_high, m->v[UI_F_CELL_HIGH]);
    if (dirty & UI_DIRTY(UI_F_CELL_LOW))  cell_apply(s_cell_low, m->v[UI_F_CELL_LOW]);
}

static void reset(void) {
    for (int f = UI_F_MOTOR; f <= UI_F_BATTERY; f++) s_temps[f].ring.obj = s_temps[f].value = NULL;
    s_heater_name = s_heater = s_cell_high = s_cell_low = NULL;
}

static void temp_range(ui_temp_t temp, int32_t *min, int32_t *max) {
    *min = 0;
    *max = s_temps[temp].full_c;
}

const ui_style_ops_t ui_style_modern = { build, update, reset, temp_range };
