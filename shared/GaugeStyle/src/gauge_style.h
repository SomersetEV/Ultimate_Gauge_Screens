#pragma once

/* Shared by the gauge screens: style numbers, the style button input, the
 * Classic and LCARS palettes and the LVGL 9 drawing helpers both styles use.
 *
 * Styles, in cycle order:
 *   0 Modern   the original look
 *   1 Classic  black face, cream numerals, chrome bezel, needles
 *   2 LCARS    black, coloured pills and segmented bars, Antonio font
 *
 * Every style shows every value of its screen. The look is secondary. */

#include <lvgl.h>
#include <stdint.h>
#include <stdbool.h>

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

/* ---- Style button (every screen listens) ----
 * A push button on the light ECU's IN3 input. The light ECU reports it in
 * its status frame (0x310, sent every 50 ms by default): byte 0 is the
 * digital input mask, IN3 = bit 2. Each press (a 0 -> 1 change) moves every
 * screen to the next style. A press within GS_STYLE_BTN_LOCKOUT_MS of the
 * last one is ignored, because the light ECU does not debounce its inputs.
 * The button state in the first frame after power-up never counts as a
 * press, so a button held at power-up does nothing. */
#define GS_STYLE_BTN_CAN_ID      0x310
#define GS_STYLE_BTN_BYTE        0
#define GS_STYLE_BTN_MASK        0x04
#define GS_STYLE_BTN_LOCKOUT_MS  250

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
