#include "gauge_style.h"
#include <math.h>

/* ---------------- Common ---------------- */

lv_obj_t *gs_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                 uint32_t color, int32_t radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(o, radius, LV_PART_MAIN);
    return o;
}

lv_obj_t *gs_label(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, lv_text_align_t align,
                   const lv_font_t *font, uint32_t color, const char *text) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_pos(l, x, y);
    lv_obj_set_size(l, w, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(l, align, LV_PART_MAIN);
    lv_obj_set_style_text_font(l, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(l, lv_color_hex(color), LV_PART_MAIN);
    lv_label_set_text(l, text);
    return l;
}

lv_obj_t *gs_arc_band(lv_obj_t *parent, int32_t cx, int32_t cy, int32_t r, int32_t width,
                      int32_t a0, int32_t a1, uint32_t color) {
    lv_obj_t *a = lv_arc_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_remove_flag(a, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(a, cx - r, cy - r);
    lv_obj_set_size(a, 2 * r, 2 * r);
    lv_arc_set_bg_angles(a, a0, a1);
    lv_obj_set_style_arc_width(a, width, LV_PART_MAIN);
    lv_obj_set_style_arc_color(a, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_arc_opa(a, LV_OPA_COVER, LV_PART_MAIN);
    return a;
}

int32_t gs_map(int32_t value, int32_t min, int32_t max, int32_t span) {
    if (value <= min) return 0;
    if (value >= max) return span;
    return (int32_t)(((int64_t)(value - min) * span) / (max - min));
}

/* ---------------- Modern ---------------- */

#define BARS_C       240   /* centre of the ring and of the screen */
#define BARS_R_OUT   232
#define BARS_R_IN    186
#define BARS_R_TIP   178   /* the leading bar reaches further in */
#define BARS_R_NUM   150
#define BARS_W       10
#define MARK_W       4

lv_obj_t *gs_md_text(lv_obj_t *parent, int32_t x, int32_t baseline, int32_t w, lv_text_align_t align,
                     const lv_font_t *font, uint32_t color, const char *text) {
    if (align == LV_TEXT_ALIGN_CENTER)     x -= w / 2;
    else if (align == LV_TEXT_ALIGN_RIGHT) x -= w;
    return gs_label(parent, x, baseline - (font->line_height - font->base_line), w, align, font, color, text);
}

void gs_md_rule(lv_obj_t *parent, int32_t y, int32_t w) {
    gs_box(parent, 240 - w / 2, y, w, 2, GS_MD_RULE, 0);
}

static int32_t text_width(const char *text, const lv_font_t *font) {
    lv_point_t size;
    lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return size.x;
}

#define PAIR_GAP 7

void gs_pair_create(gs_pair_t *p, lv_obj_t *parent, int32_t cx, int32_t baseline,
                    const lv_font_t *num_font, const char *unit) {
    const lv_font_t *uf = &ui_font_terrain_34;
    p->cx = cx;
    p->unit_w = text_width(unit, uf);
    p->num  = gs_md_text(parent, cx, baseline, 0, LV_TEXT_ALIGN_LEFT, num_font, GS_MD_WHITE, "");
    p->unit = gs_md_text(parent, cx, baseline, p->unit_w + 2, LV_TEXT_ALIGN_LEFT, uf, GS_MD_GREY, unit);
}

void gs_pair_set(gs_pair_t *p, const char *text) {
    int32_t w = text_width(text, lv_obj_get_style_text_font(p->num, LV_PART_MAIN));
    int32_t x = p->cx - (w + PAIR_GAP + p->unit_w) / 2;
    lv_obj_set_x(p->num, x);
    lv_obj_set_width(p->num, w + 2);   /* + 2 so that it never wraps */
    lv_obj_set_x(p->unit, x + w + PAIR_GAP);
    lv_label_set_text(p->num, text);
}

/* Degrees from the top, clockwise. Floats, because the bars are not a whole
 * number of degrees apart. */
static void ring_point(float deg, int32_t r, int16_t *x, int16_t *y) {
    float a = deg * 3.14159265f / 180.0f;
    *x = (int16_t)lroundf(BARS_C + r * sinf(a));
    *y = (int16_t)lroundf(BARS_C - r * cosf(a));
}

/* The bar's own area on the screen, with room for its width */
static void bar_area(const gs_bars_t *b, int i, lv_area_t *a) {
    int32_t m = BARS_W / 2 + 2;
    a->x1 = LV_MIN(b->pt[i].x0, b->pt[i].xt) - m;
    a->y1 = LV_MIN(b->pt[i].y0, b->pt[i].yt) - m;
    a->x2 = LV_MAX(b->pt[i].x0, b->pt[i].xt) + m;
    a->y2 = LV_MAX(b->pt[i].y0, b->pt[i].yt) + m;
}

static bool overlaps(const lv_area_t *a, const lv_area_t *b) {
    return a->x1 <= b->x2 && a->x2 >= b->x1 && a->y1 <= b->y2 && a->y2 >= b->y1;
}

static void bars_draw(lv_event_t *e) {
    const gs_bars_t *b = lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = BARS_W;
    for (int i = 0; i < b->n; i++) {
        lv_area_t a;
        bar_area(b, i, &a);
        if (!overlaps(&a, &layer->_clip_area)) continue;
        d.color = lv_color_hex(b->color[i]);
        d.p1.x = b->pt[i].x0;
        d.p1.y = b->pt[i].y0;
        d.p2.x = b->tip[i] ? b->pt[i].xt : b->pt[i].x1;
        d.p2.y = b->tip[i] ? b->pt[i].yt : b->pt[i].y1;
        lv_draw_line(layer, &d);
    }
    if (b->mark >= 0) {
        d.width = MARK_W;
        d.color = lv_color_hex(GS_MD_GREY);
        d.p1.x = b->mark_pt.x0; d.p1.y = b->mark_pt.y0;
        d.p2.x = b->mark_pt.xt; d.p2.y = b->mark_pt.yt;
        lv_draw_line(layer, &d);
    }
}

void gs_bars_create(gs_bars_t *b, lv_obj_t *parent, int32_t a0, int32_t a1, uint8_t n, int8_t mark) {
    if (n > GS_BARS_MAX) n = GS_BARS_MAX;
    b->a0 = a0; b->a1 = a1; b->n = n; b->mark = mark;
    for (int i = 0; i < n; i++) {
        float deg = a0 + (a1 - a0) * (i + 0.5f) / n;
        ring_point(deg, BARS_R_OUT, &b->pt[i].x0, &b->pt[i].y0);
        ring_point(deg, BARS_R_IN,  &b->pt[i].x1, &b->pt[i].y1);
        ring_point(deg, BARS_R_TIP, &b->pt[i].xt, &b->pt[i].yt);
        b->color[i] = GS_MD_OFF;
        b->tip[i]   = false;
    }
    if (mark >= 0) {
        float deg = a0 + (float)((a1 - a0) * mark) / n;
        ring_point(deg, BARS_R_OUT + 2, &b->mark_pt.x0, &b->mark_pt.y0);
        ring_point(deg, BARS_R_TIP - 2, &b->mark_pt.xt, &b->mark_pt.yt);
    }
    b->obj = gs_box(parent, 0, 0, 2 * BARS_C, 2 * BARS_C, 0, 0);
    lv_obj_set_style_bg_opa(b->obj, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_add_event_cb(b->obj, bars_draw, LV_EVENT_DRAW_MAIN, b);
}

void gs_bars_set(gs_bars_t *b, int32_t from, int32_t to, uint32_t color, uint32_t lead) {
    int32_t lo = LV_MIN(from, to), hi = LV_MAX(from, to);
    int32_t tip = to > from ? to - 1 : to;
    for (int32_t i = 0; i < b->n; i++) {
        bool     lit = i >= lo && i < hi;
        bool     t   = lit && i == tip;
        uint32_t c   = t ? lead : (lit ? color : GS_MD_OFF);
        if (c == b->color[i] && t == b->tip[i]) continue;
        b->color[i] = c;
        b->tip[i]   = t;
        lv_area_t a;
        bar_area(b, i, &a);
        lv_obj_invalidate_area(b->obj, &a);
    }
}

void gs_bars_number(gs_bars_t *b, lv_obj_t *parent, int32_t pos, int32_t span, const char *text) {
    int16_t x, y;
    ring_point(b->a0 + (float)((b->a1 - b->a0) * pos) / span, BARS_R_NUM, &x, &y);
    gs_md_text(parent, x, y + 10, 70, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, text);
}

/* ---------------- Classic ---------------- */

static lv_obj_t *ring(lv_obj_t *parent, int32_t inset, int32_t border, uint32_t color) {
    lv_obj_t *o = gs_box(parent, inset, inset, 480 - 2 * inset, 480 - 2 * inset, 0, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_border_width(o, border, LV_PART_MAIN);
    lv_obj_set_style_border_color(o, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, LV_PART_MAIN);
    return o;
}

void gs_cl_face(lv_obj_t *scr) {
    lv_obj_set_style_bg_color(scr, lv_color_hex(GS_CL_FACE), LV_PART_MAIN);
    ring(scr, 4, 16, GS_CL_CHROME);
    ring(scr, 20, 2, GS_CL_RIM);
}

lv_obj_t *gs_cl_scale(lv_obj_t *parent, int32_t cx, int32_t cy, int32_t r,
                      int32_t a0, int32_t sweep, int32_t min, int32_t max,
                      uint32_t ticks, uint32_t major_every, const char *text[],
                      const lv_font_t *font) {
    lv_obj_t *s = lv_scale_create(parent);
    lv_obj_remove_style_all(s);
    lv_obj_remove_flag(s, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(s, cx - r, cy - r);
    lv_obj_set_size(s, 2 * r, 2 * r);
    lv_scale_set_mode(s, LV_SCALE_MODE_ROUND_INNER);
    lv_scale_set_range(s, min, max);
    lv_scale_set_angle_range(s, sweep);
    lv_scale_set_rotation(s, a0);
    lv_scale_set_total_tick_count(s, ticks);
    lv_scale_set_major_tick_every(s, major_every);
    lv_scale_set_label_show(s, font != NULL);
    if (text) lv_scale_set_text_src(s, text);

    lv_color_t cream = lv_color_hex(GS_CL_CREAM);
    lv_obj_set_style_arc_width(s, 2, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s, cream, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(s, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_set_style_length(s, r / 14 + 4, LV_PART_ITEMS);
    lv_obj_set_style_line_width(s, 2, LV_PART_ITEMS);
    lv_obj_set_style_line_color(s, cream, LV_PART_ITEMS);
    lv_obj_set_style_line_opa(s, LV_OPA_COVER, LV_PART_ITEMS);

    lv_obj_set_style_length(s, r / 8 + 6, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(s, 4, LV_PART_INDICATOR);
    lv_obj_set_style_line_color(s, cream, LV_PART_INDICATOR);
    lv_obj_set_style_line_opa(s, LV_OPA_COVER, LV_PART_INDICATOR);
    if (font) {
        lv_obj_set_style_text_font(s, font, LV_PART_INDICATOR);
        lv_obj_set_style_text_color(s, cream, LV_PART_INDICATOR);
        lv_obj_set_style_text_opa(s, LV_OPA_COVER, LV_PART_INDICATOR);
    }
    return s;
}

lv_obj_t *gs_cl_window(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                       const lv_font_t *font) {
    lv_obj_t *box = gs_box(parent, x, y, w, h, 0x000000, 4);
    lv_obj_set_style_border_width(box, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(box, lv_color_hex(GS_CL_CREAM), LV_PART_MAIN);
    lv_obj_set_style_border_opa(box, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_t *l = gs_label(box, 0, 0, w - 4, LV_TEXT_ALIGN_CENTER, font, GS_CL_CREAM, "");
    lv_obj_align(l, LV_ALIGN_CENTER, 0, 0);
    return l;
}

static lv_obj_t *needle_line(lv_obj_t *parent, int32_t width, uint32_t color) {
    lv_obj_t *l = lv_line_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_line_width(l, width, LV_PART_MAIN);
    lv_obj_set_style_line_color(l, lv_color_hex(color), LV_PART_MAIN);
    lv_obj_set_style_line_opa(l, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_line_rounded(l, true, LV_PART_MAIN);
    return l;
}

/* Place a 2-point line between (x0,y0) and (x1,y1). The object sits at the
 * points' bounding box, so a move only redraws the area around the needle. */
static void place_line(lv_obj_t *l, lv_point_precise_t *pts,
                       int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t mx = LV_MIN(x0, x1), my = LV_MIN(y0, y1);
    lv_obj_invalidate(l);
    lv_obj_set_pos(l, mx, my);
    pts[0].x = x0 - mx; pts[0].y = y0 - my;
    pts[1].x = x1 - mx; pts[1].y = y1 - my;
    lv_line_set_points(l, pts, 2);
}

static void polar(int32_t cx, int32_t cy, int32_t r, int32_t deg, int32_t *x, int32_t *y) {
    deg %= 360;
    if (deg < 0) deg += 360;
    *x = cx + (int32_t)(((int64_t)r * lv_trigo_cos((int16_t)deg)) >> LV_TRIGO_SHIFT);
    *y = cy + (int32_t)(((int64_t)r * lv_trigo_sin((int16_t)deg)) >> LV_TRIGO_SHIFT);
}

void gs_needle_create(gs_needle_t *n, lv_obj_t *parent, int32_t cx, int32_t cy,
                      int32_t len, int32_t width, int32_t cap_r,
                      int32_t a0, int32_t sweep, int32_t min, int32_t max) {
    n->cx = cx; n->cy = cy; n->len = len; n->tail = len / 6;
    n->a0 = a0; n->sweep = sweep; n->min = min; n->max = max;
    n->last_deg = INT32_MIN;
    n->shaft = needle_line(parent, width, GS_CL_CREAM);
    n->tip   = needle_line(parent, width, GS_CL_ORANGE);
    n->cap = gs_box(parent, cx - cap_r, cy - cap_r, 2 * cap_r, 2 * cap_r, GS_CL_CAP, LV_RADIUS_CIRCLE);
    lv_obj_set_style_border_width(n->cap, 2, LV_PART_MAIN);
    lv_obj_set_style_border_color(n->cap, lv_color_hex(GS_CL_CHROME), LV_PART_MAIN);
    lv_obj_set_style_border_opa(n->cap, LV_OPA_COVER, LV_PART_MAIN);
    gs_needle_set(n, min);
}

void gs_needle_set(gs_needle_t *n, int32_t value) {
    int32_t deg = n->a0 + gs_map(value, n->min, n->max, n->sweep);
    if (deg == n->last_deg) return;
    n->last_deg = deg;

    int32_t tx, ty, ex, ey, mx, my;
    polar(n->cx, n->cy, -n->tail, deg, &tx, &ty);           /* tail end */
    polar(n->cx, n->cy, n->len, deg, &ex, &ey);             /* point    */
    polar(n->cx, n->cy, n->len * 72 / 100, deg, &mx, &my);  /* tip start */
    place_line(n->shaft, n->shaft_pts, tx, ty, ex, ey);
    place_line(n->tip, n->tip_pts, mx, my, ex, ey);
}

/* ---------------- LCARS ---------------- */

lv_obj_t *gs_lc_pill(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                     uint32_t color, bool round_l, bool round_r) {
    lv_obj_t *p = gs_box(parent, x, y, w, h, color, h / 2);
    if (!round_l) gs_box(parent, x, y, w / 2, h, color, 0);
    if (!round_r) gs_box(parent, x + w / 2, y, w - w / 2, h, color, 0);
    return p;
}

void gs_lc_header(lv_obj_t *parent, const char *title, const char *code) {
    gs_lc_pill(parent, 96, 50, 72, 30, GS_LC_LILAC, true, false);
    gs_label(parent, 178, 47, 150, LV_TEXT_ALIGN_LEFT, &ui_font_antonio_36, GS_LC_ORANGE, title);
    gs_lc_pill(parent, 330, 50, 54, 30, GS_LC_PEACH, false, true);
    gs_label(parent, 330, 54, 46, LV_TEXT_ALIGN_RIGHT, &ui_font_antonio_22, 0x000000, code);
}

void gs_segbar_create(gs_segbar_t *b, lv_obj_t *parent, int32_t x, int32_t y,
                      int32_t w, int32_t h, uint8_t n, int32_t gap) {
    if (n > GS_SEG_MAX) n = GS_SEG_MAX;
    b->n = n;
    int32_t total = w - gap * (n - 1);
    for (uint8_t i = 0; i < n; i++) {
        /* Spread the rounding over the segments so the bar ends at x + w */
        int32_t sx = x + (total * i) / n + gap * i;
        int32_t ex = x + (total * (i + 1)) / n + gap * i;
        b->seg[i] = gs_box(parent, sx, y, ex - sx, h, GS_LC_OFF, 0);
        b->color[i] = GS_LC_OFF;
    }
}

void gs_segbar_set(gs_segbar_t *b, int32_t a, int32_t z, uint32_t color,
                   uint32_t (*color_of)(int32_t i)) {
    int32_t lo = LV_MIN(a, z), hi = LV_MAX(a, z);
    for (int32_t i = 0; i < b->n; i++) {
        uint32_t c = (i >= lo && i < hi) ? (color_of ? color_of(i) : color) : GS_LC_OFF;
        if (c == b->color[i]) continue;
        b->color[i] = c;
        lv_obj_set_style_bg_color(b->seg[i], lv_color_hex(c), LV_PART_MAIN);
    }
}
