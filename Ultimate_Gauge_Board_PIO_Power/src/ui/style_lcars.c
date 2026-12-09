/* LCARS style: AMPS and KW rows, each a big number over a segmented bar that
 * grows from a zero marker. Orange = discharge, blue = regen / charging. */

#include "ui_styles.h"

#define SEGS     24
#define BAR_X    60
#define BAR_W    360
#define BAR_GAP  3

typedef struct {
    lv_obj_t   *num;
    gs_segbar_t bar;
    int32_t     min, max;
} row_t;

static row_t     s_amps = { .min = UI_AMPS_MIN, .max = UI_AMPS_MAX };
static row_t     s_kw   = { .min = UI_KW_MIN,   .max = UI_KW_MAX };
static lv_obj_t *s_status, *s_status_txt;
static int       s_status_state;   /* -1 regen, 0 standby, 1 discharge */

static void create_row(lv_obj_t *scr, row_t *r, int32_t y, const char *name, uint32_t color) {
    gs_lc_pill(scr, 60, y, 122, 44, color, true, false);
    gs_label(scr, 60, y + 11, 114, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_22, 0x000000, name);
    r->num = gs_label(scr, 190, y - 9, 230, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_60, GS_LC_PEACH, "");
    gs_segbar_create(&r->bar, scr, BAR_X, y + 56, BAR_W, 18, SEGS, BAR_GAP);

    /* Zero marker, in the gap before the zero segment */
    int32_t z = gs_map(0, r->min, r->max, SEGS);
    int32_t x = BAR_X + ((BAR_W - BAR_GAP * (SEGS - 1)) * z) / SEGS + BAR_GAP * z;
    gs_box(scr, x - 3, y + 50, 3, 30, GS_LC_PEACH, 0);
}

static void row_apply(row_t *r, int32_t v) {
    lv_label_set_text_fmt(r->num, "%ld", (long)v);
    int32_t z = gs_map(0, r->min, r->max, SEGS);
    int32_t k = gs_map(v, r->min, r->max, SEGS);
    if (v > 0 && k == z) k = z + 1;   /* any current lights at least one segment */
    if (v < 0 && k == z) k = z - 1;
    gs_segbar_set(&r->bar, z, k, v < 0 ? GS_LC_SKY : GS_LC_ORANGE, NULL);
}

static void status_apply(int32_t amps) {
    int state = amps < 0 ? -1 : (amps > 0 ? 1 : 0);
    if (state == s_status_state) return;
    s_status_state = state;
    uint32_t c = state < 0 ? GS_LC_SKY : (state > 0 ? GS_LC_ORANGE : GS_LC_LILAC);
    lv_obj_set_style_bg_color(s_status, lv_color_hex(c), LV_PART_MAIN);
    lv_label_set_text(s_status_txt, state < 0 ? "REGEN / CHARGE" : (state > 0 ? "DISCHARGE" : "STANDBY"));
}

static void build(lv_obj_t *scr) {
    gs_lc_header(scr, "POWER", "0521");
    create_row(scr, &s_amps, 104, "AMPS", GS_LC_ORANGE);
    create_row(scr, &s_kw, 234, "kW", GS_LC_LILAC);
    s_status = gs_lc_pill(scr, 140, 350, 200, 34, GS_LC_LILAC, true, true);
    s_status_txt = gs_label(scr, 140, 356, 200, LV_TEXT_ALIGN_CENTER, &ui_font_antonio_22, 0x000000, "");
    s_status_state = 2;   /* forces the first status_apply */
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & UI_DIRTY_AMPS) {
        row_apply(&s_amps, m->amps);
        status_apply(m->amps);
    }
    if (dirty & UI_DIRTY_KW) row_apply(&s_kw, m->kw);
}

static void reset(void) {
    s_amps.num = s_kw.num = NULL;
    s_status = s_status_txt = NULL;
}

const ui_style_ops_t ui_style_lcars = { build, update, reset };
