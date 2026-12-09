/* Modern style: the original look. Two arcs, amps on top, kW underneath. */

#include "ui_styles.h"

#define COLOR_ARC_BG     0x1a2a1a
#define COLOR_ARC_IDLE   0xd7dbd7   /* until the value first reaches zero */
#define COLOR_NEGATIVE   0x2196F3   /* blue: regen / charging */
#define COLOR_POSITIVE   0x4CAF50   /* green: discharging */

typedef struct {
    lv_obj_t  *arc;
    lv_obj_t  *label;
    uint32_t   color;
    bool       seen_nonneg;   /* kept across style changes, like the original */
    const char *fmt;
} gauge_t;

static gauge_t s_amps = { NULL, NULL, 0, false, "%ldA" };
static gauge_t s_kw   = { NULL, NULL, 0, false, "%ldkW" };

static lv_obj_t *create_arc(lv_obj_t *parent, int32_t min, int32_t max) {
    lv_obj_t *arc = lv_arc_create(parent);
    lv_obj_set_pos(arc, 35, 35);
    lv_obj_set_size(arc, 410, 410);
    lv_arc_set_range(arc, min, max);   /* value starts at min */
    lv_arc_set_bg_angles(arc, 210, 330);
    lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(arc, 20, LV_PART_MAIN);
    lv_obj_set_style_arc_color(arc, lv_color_hex(COLOR_ARC_BG), LV_PART_MAIN);
    lv_obj_set_style_arc_width(arc, 20, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(arc, lv_color_hex(COLOR_ARC_IDLE), LV_PART_INDICATOR);
    lv_obj_set_style_line_opa(arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(arc, true, LV_PART_INDICATOR);
    return arc;
}

static lv_obj_t *create_label(lv_obj_t *parent, int32_t y, const lv_font_t *font, const char *text) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, 0, y);
    lv_obj_set_size(label, 480, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_label_set_text(label, text);
    return label;
}

static void gauge_apply(gauge_t *g, int32_t value) {
    lv_arc_set_value(g->arc, value);

    if (value >= 0) g->seen_nonneg = true;
    uint32_t c = !g->seen_nonneg ? COLOR_ARC_IDLE : (value < 0 ? COLOR_NEGATIVE : COLOR_POSITIVE);
    if (c != g->color) {
        g->color = c;
        lv_obj_set_style_arc_color(g->arc, lv_color_hex(c), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(g->arc, lv_color_hex(c), LV_PART_KNOB);
    }

    lv_label_set_text_fmt(g->label, g->fmt, (long)value);
}

static void build(lv_obj_t *scr) {
    /* Order matters: it matches the original z-order */
    s_amps.arc = create_arc(scr, UI_AMPS_MIN, UI_AMPS_MAX);
    s_amps.label = create_label(scr, 87, &ui_font_landroverlarger, "");
    create_label(scr, 149, &ui_font_landroverlarger, "Amps");
    create_label(scr, 285, &ui_font_land_rover, "Power");

    s_kw.arc = create_arc(scr, UI_KW_MIN, UI_KW_MAX);
    lv_arc_set_mode(s_kw.arc, LV_ARC_MODE_REVERSE);
    lv_arc_set_rotation(s_kw.arc, 180);
    s_kw.label = create_label(scr, 339, &ui_font_landroverlarger, "");

    s_amps.color = s_kw.color = COLOR_ARC_IDLE;
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & UI_DIRTY_AMPS) gauge_apply(&s_amps, m->amps);
    if (dirty & UI_DIRTY_KW)   gauge_apply(&s_kw, m->kw);
}

static void reset(void) {
    s_amps.arc = s_amps.label = NULL;
    s_kw.arc = s_kw.label = NULL;
}

const ui_style_ops_t ui_style_modern = { build, update, reset };
