#pragma once

/* Private to the UI: the model the dispatcher keeps, and the interface
 * each style implements. */

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int32_t amps;
    int32_t kw;
    int32_t kw_tenths;   /* the same, more exactly */
    bool    charging;
} ui_model_t;

#define UI_DIRTY_AMPS  (1u << 0)
#define UI_DIRTY_KW    (1u << 1)
#define UI_DIRTY_CHARGE (1u << 2)
#define UI_DIRTY_ALL   0xFFFFFFFFu

typedef struct {
    void (*build)(lv_obj_t *scr);                           /* create widgets */
    void (*update)(const ui_model_t *m, uint32_t dirty);    /* apply changed values */
    void (*reset)(void);                                    /* forget widgets after delete */
} ui_style_ops_t;

/* The number to show for the power: "62", or "-6.9" while charging. */
void ui_kw_text(const ui_model_t *m, char *buf, size_t len);

extern const ui_style_ops_t ui_style_modern;
extern const ui_style_ops_t ui_style_classic;
extern const ui_style_ops_t ui_style_lcars;

#ifdef __cplusplus
}
#endif
