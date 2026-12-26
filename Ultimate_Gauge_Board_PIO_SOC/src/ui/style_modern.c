/* Modern style: a ring of bars for the state of charge, white with an orange
 * leading bar, all red when low. Big percentage, 12 V system underneath. */

#include "ui_styles.h"

#define BARS  40   /* 2.5 % each */

static gs_bars_t  s_ring;
static gs_pair_t  s_volts;
static lv_obj_t  *s_soc, *s_title;

static void build(lv_obj_t *scr) {
    lv_obj_set_style_bg_color(scr, lv_color_hex(GS_MD_FACE), LV_PART_MAIN);
    gs_bars_create(&s_ring, scr, -130, 130, BARS, -1);
    gs_bars_number(&s_ring, scr, 0,   100, "0");
    gs_bars_number(&s_ring, scr, 50,  100, "50");
    gs_bars_number(&s_ring, scr, 100, 100, "100");

    s_title = gs_md_text(scr, 240, 156, 190, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, "");
    s_soc   = gs_md_text(scr, 240, 264, 260, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_124, GS_MD_WHITE, "");
    gs_md_text(scr, 240, 302, 80, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_34, GS_MD_GREY, "%");
    gs_md_rule(scr, 326, 160);
    gs_pair_create(&s_volts, scr, 240, 386, &ui_font_terrain_60, "V");
    gs_md_text(scr, 240, 426, 200, LV_TEXT_ALIGN_CENTER, &ui_font_terrain_28, GS_MD_GREY, "12 V SYSTEM");
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & (UI_DIRTY_SOC | UI_DIRTY_LOW)) {
        int32_t k = 0;
        if (m->soc == UI_NO_DATA) {
            lv_label_set_text(s_soc, "--");
        } else {
            lv_label_set_text_fmt(s_soc, "%ld", (long)m->soc);
            k = gs_map(m->soc * 10 + 1000 / BARS / 2, 0, 1000, BARS);   /* nearest bar */
            if (m->soc > 0 && k == 0) k = 1;
        }
        gs_bars_set(&s_ring, 0, k, m->low ? GS_MD_RED : GS_MD_WHITE, m->low ? GS_MD_RED : GS_MD_ORANGE);
    }
    if (dirty & UI_DIRTY_LOW) {
        lv_obj_set_style_text_color(s_soc, lv_color_hex(m->low ? GS_MD_RED : GS_MD_WHITE), LV_PART_MAIN);
        lv_obj_set_style_text_color(s_title, lv_color_hex(m->low ? GS_MD_RED : GS_MD_GREY), LV_PART_MAIN);
        lv_label_set_text(s_title, m->low ? "LOW BATTERY" : "BATTERY");
    }
    if (dirty & UI_DIRTY_VOLT) {
        char buf[16];
        ui_format_volts(buf, sizeof(buf), m->decivolts);
        gs_pair_set(&s_volts, buf);
    }
}

static void reset(void) {
    s_ring.obj = s_soc = s_title = NULL;
    s_volts.num = s_volts.unit = NULL;
}

const ui_style_ops_t ui_style_modern = { build, update, reset };
