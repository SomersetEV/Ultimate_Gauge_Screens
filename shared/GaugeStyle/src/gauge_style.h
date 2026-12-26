#pragma once

/* Shared by the gauge screens: style numbers, the style button input, and
 * each style's palette and LVGL 9 drawing helpers.
 *
 * Styles, in cycle order:
 *   0 Modern   ring of chunky white bars led by an orange one, Saira font
 *   1 Classic  black face, cream numerals, chrome bezel, needles
 *   2 LCARS    black, coloured pills and segmented bars, Antonio font
 *
 * Every style shows every value of its screen. The look is secondary. */

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>
#include "gs_style_input.h"   /* CAN style frame and style button */

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Styles ---- */
typedef enum {
    GS_STYLE_MODERN  = 0,
    GS_STYLE_CLASSIC = 1,
    GS_STYLE_LCARS   = 2,
    GS_STYLE_COUNT
} gs_style_t;

/* Shown until a style has been chosen and saved. Same as the speedo's UI_STYLE_DEFAULT. */
#define GS_STYLE_DEFAULT GS_STYLE_LCARS

/* ---- Modern palette ---- */
#define GS_MD_FACE    0x0e100d
#define GS_MD_WHITE   0xeef0ea
#define GS_MD_GREY    0xa3a99c   /* labels, units and scale numbers */
#define GS_MD_OFF     0x2a2e28   /* unlit bar */
#define GS_MD_RULE    0x3a3f36
#define GS_MD_ORANGE  0xff7a1f   /* leading bar */
#define GS_MD_GREEN   0x8fd06a   /* regen */
#define GS_MD_RED     0xff4b3a   /* low battery */

/* ---- Classic palette ---- */
#define GS_CL_FACE    0x11110f
#define GS_CL_CREAM   0xefe6cf
#define GS_CL_ORANGE  0xe8742a
#define GS_CL_RED     0xc23b2a
#define GS_CL_LOWTXT  0xff6a55   /* warning text on the black face */
#define GS_CL_BLUE    0x8fb3d4
#define GS_CL_CHROME  0x8d8d88
#define GS_CL_RIM     0x3a3a36
#define GS_CL_CAP     0x2a2a27
#define GS_CL_LAMP_OFF 0x262622
#define GS_CL_LAMP_GRN 0x5fbf4a
#define GS_CL_LAMP_AMB 0xf0a020

/* ---- LCARS palette ---- */
#define GS_LC_ORANGE  0xff9c00
#define GS_LC_PEACH   0xffcc99
#define GS_LC_LILAC   0xcc99cc
#define GS_LC_BLUE    0x9999ff
#define GS_LC_SKY     0x99ccff
#define GS_LC_RED     0xcc4444
#define GS_LC_GOLD    0xffcc66
#define GS_LC_OFF     0x2b2118   /* unlit segment */
#define GS_LC_DIM     0x262633   /* unlit pill */
#define GS_LC_DIMTXT  0x55557a

/* Antonio Bold (SIL OFL, see OFL-Antonio.txt): capitals, digits, "k", "m", " %+-./:°×".
 * The 110 px size has digits and " %-." only. */
LV_FONT_DECLARE(ui_font_antonio_22);
LV_FONT_DECLARE(ui_font_antonio_36);
LV_FONT_DECLARE(ui_font_antonio_60);
LV_FONT_DECLARE(ui_font_antonio_110);

/* Saira Semi Condensed SemiBold (SIL OFL, see OFL-Saira.txt). "-" is drawn as
 * a true minus sign. Each size has only the characters its screens use:
 *   28 capitals, digits, " .-"      34 digits, "AVWkm", " .%-"
 *   60 digits, " .-Â°" (degree)       124 digits, " .-" */
LV_FONT_DECLARE(ui_font_terrain_28);
LV_FONT_DECLARE(ui_font_terrain_34);
LV_FONT_DECLARE(ui_font_terrain_60);
LV_FONT_DECLARE(ui_font_terrain_124);

/* ---- Common ---- */

/* Plain object with no theme styles: a filled box, or a circle with radius. */
lv_obj_t *gs_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                 uint32_t color, int32_t radius);

/* Label of width w at (x, y). align is LV_TEXT_ALIGN_LEFT/CENTER/RIGHT. */
lv_obj_t *gs_label(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, lv_text_align_t align,
                   const lv_font_t *font, uint32_t color, const char *text);

/* Background-only arc band from angle a0 to a1 (LVGL angles: 0 = east,
 * clockwise), centred on (cx, cy) with outer radius r. */
lv_obj_t *gs_arc_band(lv_obj_t *parent, int32_t cx, int32_t cy, int32_t r, int32_t width,
                      int32_t a0, int32_t a1, uint32_t color);

/* Map value in [min, max] to [0, span], clamped. */
int32_t gs_map(int32_t value, int32_t min, int32_t max, int32_t span);

/* ---- Modern ---- */

/* Label placed by its baseline. x is the left edge, centre or right edge of
 * the text, to match align. w is the label's width. */
lv_obj_t *gs_md_text(lv_obj_t *parent, int32_t x, int32_t baseline, int32_t w, lv_text_align_t align,
                     const lv_font_t *font, uint32_t color, const char *text);

/* Thin horizontal rule, centred on the 480 px screen. */
void gs_md_rule(lv_obj_t *parent, int32_t y, int32_t w);

/* A number with a smaller grey unit after it, centred together on cx. */
typedef struct {
    lv_obj_t *num, *unit;
    int32_t   cx, unit_w;
} gs_pair_t;

void gs_pair_create(gs_pair_t *p, lv_obj_t *parent, int32_t cx, int32_t baseline,
                    const lv_font_t *num_font, const char *unit);
void gs_pair_set(gs_pair_t *p, const char *text);

/* Ring of n radial bars, centred on (240, 240), from angle a0 to a1 in
 * degrees: 0 = top, clockwise positive. a1 may be less than a0. It is a single
 * object that draws its own bars, and a change redraws only the bars that
 * changed. b must outlive the screen (use a static). */
#define GS_BARS_MAX 40
typedef struct {
    lv_obj_t *obj;
    int32_t   a0, a1;
    int8_t    mark;                /* zero marker before this bar, -1 = none */
    uint8_t   n;
    struct { int16_t x0, y0, x1, y1, xt, yt; } pt[GS_BARS_MAX], mark_pt;  /* outer, inner, inner when leading */
    uint32_t  color[GS_BARS_MAX];
    bool      tip[GS_BARS_MAX];
} gs_bars_t;

void gs_bars_create(gs_bars_t *b, lv_obj_t *parent, int32_t a0, int32_t a1, uint8_t n, int8_t mark);

/* Light the bars between positions from and to (0..n, either order). The bar
 * at the to end leads: it is longer and drawn in lead. */
void gs_bars_set(gs_bars_t *b, int32_t from, int32_t to, uint32_t color, uint32_t lead);

/* Scale number inside the ring, at pos out of span along it. */
void gs_bars_number(gs_bars_t *b, lv_obj_t *parent, int32_t pos, int32_t span, const char *text);

/* ---- Classic ---- */

/* Black face and chrome bezel on a 480 x 480 screen. */
void gs_cl_face(lv_obj_t *scr);

/* Round scale with ticks (and labels when text is not NULL), centred on
 * (cx, cy), outer radius r, from angle a0 over sweep degrees.
 * ticks = total tick count, major_every = a major tick every n ticks.
 * text = NULL-terminated label list, one per major tick. */
lv_obj_t *gs_cl_scale(lv_obj_t *parent, int32_t cx, int32_t cy, int32_t r,
                      int32_t a0, int32_t sweep, int32_t min, int32_t max,
                      uint32_t ticks, uint32_t major_every, const char *text[],
                      const lv_font_t *font);

/* Bordered black number window. Returns the label inside it. */
lv_obj_t *gs_cl_window(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                       const lv_font_t *font);

/* Needle: cream shaft with an orange tip, a short tail and a pivot cap.
 * Redraws only when the angle changes by a whole degree. */
typedef struct {
    lv_obj_t *shaft, *tip, *cap;
    lv_point_precise_t shaft_pts[2], tip_pts[2];
    int32_t cx, cy, len, tail;
    int32_t a0, sweep, min, max;
    int32_t last_deg;
} gs_needle_t;

void gs_needle_create(gs_needle_t *n, lv_obj_t *parent, int32_t cx, int32_t cy,
                      int32_t len, int32_t width, int32_t cap_r,
                      int32_t a0, int32_t sweep, int32_t min, int32_t max);
void gs_needle_set(gs_needle_t *n, int32_t value);

/* ---- LCARS ---- */

/* Pill of height h; round_l / round_r pick which ends are rounded.
 * Returns the rounded part, which carries the colour. */
lv_obj_t *gs_lc_pill(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                     uint32_t color, bool round_l, bool round_r);

/* Header bar: lilac block, orange title, peach block with a code. */
void gs_lc_header(lv_obj_t *parent, const char *title, const char *code);

/* Segmented bar: n segments, segments [a, b) lit. Recolours only segments
 * whose colour changes. */
#define GS_SEG_MAX 32
typedef struct {
    lv_obj_t *seg[GS_SEG_MAX];
    uint32_t  color[GS_SEG_MAX];
    uint8_t   n;
} gs_segbar_t;

void gs_segbar_create(gs_segbar_t *b, lv_obj_t *parent, int32_t x, int32_t y,
                      int32_t w, int32_t h, uint8_t n, int32_t gap);
/* Light [a, b) (either order). color_of(i) may be NULL to use color. */
void gs_segbar_set(gs_segbar_t *b, int32_t a, int32_t z, uint32_t color,
                   uint32_t (*color_of)(int32_t i));

#ifdef __cplusplus
}
#endif
