/* Modern style: a ring of bars for kW that grows from a zero marker, white with
 * an orange leading bar, or green for regen and charging. Big kW number, amps underneath. */

#include "ui_styles.h"

#define BARS     37   /* 10 kW each, so that zero falls between two bars */
#define KW_SPAN  (UI_KW_MAX - UI_KW_MIN)

static gs_bars_t  s_ring;
static gs_pair_t  s_amps;
static lv_obj_t  *s_kw, *s_title;
static int        s_regen;   /* 0 or 1, -1 = not drawn yet */
static bool       s_charging;

static void build(lv_obj_t *scr) {
    lv_obj_set_style_bg_color(scr, lv_color_hex(GS_MD_FACE), LV_PART_MAIN);
    gs_bars_create(&s_ring, scr, -130, 130, BARS, gs_map(0, UI_KW_MIN, UI_KW_MAX, BARS));
    gs_bars_number(&s_ring, scr, 0 - UI_KW_MIN,   KW_SPAN, "0");
    gs_bars_number(&s_ring, scr, 100 - UI_KW_MIN, KW_SPAN, "100");
    gs_bars_number(&s_ring, scr, 200 - UI_KW_MIN, KW_SPAN, "200");
    gs_bars_number(&s_ring, scr, 300 - UI_KW_MIN, KW_SPAN, "300");

    s_title = gs_md_text(scr, 240, 156, 160, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, "");
    s_kw    = gs_md_text(scr, 240, 264, 320, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_124, GS_MD_WHITE, "");
    gs_md_text(scr, 240, 302, 80, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_34, GS_MD_GREY, "kW");
    gs_md_rule(scr, 326, 160);
    gs_pair_create(&s_amps, scr, 240, 386, &ui_font_terrain_60, "A");
    gs_md_text(scr, 240, 426, 160, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, "CURRENT");
    s_regen = -1;
}

static void kw_apply(const ui_model_t *m) {
    const int32_t kw = m->kw;
    const bool    charging = m->charging;
    int regen = charging ? m->kw_tenths < 0 : kw < 0;
    if (regen != s_regen || charging != s_charging) {
        s_regen    = regen;
        s_charging = charging;
        lv_obj_set_style_text_color(s_kw, lv_color_hex(regen ? GS_MD_GREEN : GS_MD_WHITE), LV_PART_MAIN);
        lv_obj_set_style_text_color(s_title, lv_color_hex(regen || charging ? GS_MD_GREEN : GS_MD_GREY), LV_PART_MAIN);
        lv_label_set_text(s_title, charging ? "CHARGING" : regen ? "REGEN" : "POWER");
    }
    char buf[16];
    ui_kw_text(m, buf, sizeof(buf));
    lv_label_set_text(s_kw, buf);
    /* "-50.5" is wide enough to reach the scale's 0 on the left */
    lv_obj_set_style_translate_x(s_kw, charging && m->kw <= -10 ? 12 : 0, LV_PART_MAIN);

    int32_t z = s_ring.mark;
    int32_t k = gs_map(kw + KW_SPAN / BARS / 2, UI_KW_MIN, UI_KW_MAX, BARS);   /* nearest bar */
    if (kw > 0 && k <= z) k = z + 1;   /* any power lights at least one bar */
    if (kw < 0 && k >= z) k = z - 1;
    gs_bars_set(&s_ring, z, k, regen ? GS_MD_GREEN : GS_MD_WHITE, regen ? GS_MD_GREEN : GS_MD_ORANGE);
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & (UI_DIRTY_KW | UI_DIRTY_CHARGE)) kw_apply(m);
    if (dirty & UI_DIRTY_AMPS) {
        char buf[16];
        lv_snprintf(buf, sizeof(buf), "%ld", (long)m->amps);
        gs_pair_set(&s_amps, buf);
    }
}

static void reset(void) {
    s_ring.obj = s_kw = s_title = NULL;
    s_amps.num = s_amps.unit = NULL;
}

const ui_style_ops_t ui_style_modern = { build, update, reset };
