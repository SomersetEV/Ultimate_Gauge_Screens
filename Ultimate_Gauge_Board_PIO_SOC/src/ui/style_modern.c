/* Modern style: the original look. SOC arc, percentage, voltage and logo. */

#include "ui_styles.h"

#define COLOR_ARC_BG   0x1a2a1a
#define COLOR_NORMAL   0xd7dbd7
#define COLOR_LOW      0xff0000

static lv_obj_t *s_arc;
static lv_obj_t *s_soc_label;
static lv_obj_t *s_volt_label;

static lv_obj_t *create_label(lv_obj_t *parent, int32_t y, const lv_font_t *font, const char *text) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_pos(label, 0, y);
    lv_obj_set_size(label, 480, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_label_set_text(label, text);
    return label;
}

static void build(lv_obj_t *scr) {
    /* SOC arc, 0-100 */
    s_arc = lv_arc_create(scr);
    lv_obj_set_pos(s_arc, 35, 35);
    lv_obj_set_size(s_arc, 410, 410);
    lv_arc_set_range(s_arc, 0, 100);
    lv_arc_set_bg_angles(s_arc, 210, 330);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 20, LV_PART_MAIN);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(COLOR_ARC_BG), LV_PART_MAIN);
    lv_obj_set_style_line_opa(s_arc, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, lv_color_hex(COLOR_NORMAL), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_arc, true, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(s_arc, 20, LV_PART_INDICATOR);

    s_soc_label = create_label(scr, 86, &ui_font_landroverlarger, "");
    create_label(scr, 148, &ui_font_landroverlarger, "State of Charge");

    lv_obj_t *logo = lv_image_create(scr);
    lv_obj_set_pos(logo, 140, 269);
    lv_image_set_src(logo, &img_logo);

    s_volt_label = create_label(scr, 221, &ui_font_land_rover, "");
}

static void update(const ui_model_t *m, uint32_t dirty) {
    if (dirty & UI_DIRTY_SOC) {
        if (m->soc == UI_NO_DATA) {
            lv_arc_set_value(s_arc, 0);
            lv_label_set_text(s_soc_label, "--%");
        } else {
            lv_arc_set_value(s_arc, m->soc);
            lv_label_set_text_fmt(s_soc_label, "%ld%%", (long)m->soc);
        }
    }
    if (dirty & UI_DIRTY_LOW) {
        lv_color_t c = lv_color_hex(m->low ? COLOR_LOW : COLOR_NORMAL);
        lv_obj_set_style_arc_color(s_arc, c, LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(s_arc, c, LV_PART_KNOB);
    }
    if (dirty & UI_DIRTY_VOLT) {
        char buf[16];
        ui_format_volts(buf, sizeof(buf), m->decivolts);
        lv_label_set_text_fmt(s_volt_label, "%sv", buf);
    }
}

static void reset(void) {
    s_arc = s_soc_label = s_volt_label = NULL;
}

const ui_style_ops_t ui_style_modern = { build, update, reset };
