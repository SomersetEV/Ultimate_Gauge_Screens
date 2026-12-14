#include "gu_overlay.h"
#include <lvgl.h>
#include <string.h>

static lv_obj_t *s_cover, *s_label, *s_number, *s_bar;

static void create(void) {
    s_cover = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(s_cover);
    lv_obj_set_size(s_cover, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(s_cover, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_cover, LV_OPA_COVER, 0);
    lv_obj_set_style_text_font(s_cover, &lv_font_montserrat_26, 0);
    lv_obj_set_style_text_color(s_cover, lv_color_white(), 0);

    s_label = lv_label_create(s_cover);
    lv_obj_align(s_label, LV_ALIGN_CENTER, 0, -50);

    s_bar = lv_bar_create(s_cover);
    lv_obj_remove_style_all(s_bar);
    lv_obj_set_size(s_bar, 280, 16);
    lv_obj_align(s_bar, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(0x30373a), 0);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(s_bar, 8, 0);
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(0xf2a33a), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_bar, 8, LV_PART_INDICATOR);

    s_number = lv_label_create(s_cover);
    lv_obj_align(s_number, LV_ALIGN_CENTER, 0, 45);
}

void gu_overlay_show(const char *text, int percent) {
    static int shown;
    if (!s_cover) {
        create();
        shown = -2;
    }
    if (strcmp(lv_label_get_text(s_label), text) != 0) lv_label_set_text(s_label, text);
    if (percent == shown) return;
    shown = percent;
    if (percent < 0) {
        lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(s_number, "");
    } else {
        lv_obj_remove_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
        lv_bar_set_value(s_bar, percent, LV_ANIM_OFF);
        lv_label_set_text_fmt(s_number, "%d%%", percent);
    }
}

void gu_overlay_draw_now(void) {
    lv_refr_now(NULL);
}

void gu_overlay_hide(void) {
    if (!s_cover) return;
    lv_obj_delete(s_cover);
    s_cover = NULL;
}
