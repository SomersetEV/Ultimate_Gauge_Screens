#pragma once

/* Private to the UI: the model the dispatcher keeps, and the interface
 * each style implements. */

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Model fields, in screen order. Temps in C, heater in W, cells in mV.
 * UI_NO_DATA means no data; the heater uses <= 0 for "off" instead. */
enum {
    UI_F_MOTOR, UI_F_INVERTER, UI_F_BATTERY, UI_F_HEATER, UI_F_CELL_HIGH, UI_F_CELL_LOW,
    UI_F_COUNT
};

typedef struct {
    int32_t v[UI_F_COUNT];
} ui_model_t;

#define UI_DIRTY(f)    (1u << (f))
#define UI_DIRTY_ALL   0xFFFFFFFFu

typedef struct {
    void (*build)(lv_obj_t *scr);                           /* create widgets */
    void (*update)(const ui_model_t *m, uint32_t dirty);    /* apply changed values */
    void (*reset)(void);                                    /* forget widgets after delete */
} ui_style_ops_t;

extern const ui_style_ops_t ui_style_modern;
extern const ui_style_ops_t ui_style_classic;
extern const ui_style_ops_t ui_style_lcars;

#ifdef __cplusplus
}
#endif
