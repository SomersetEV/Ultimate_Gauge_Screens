#pragma once

/* Private to the UI: the model the dispatcher keeps, and the interface
 * each style implements. */

#include "ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int32_t soc;         /* percent, or UI_NO_DATA */
    bool    low;
    int32_t decivolts;   /* volts x 10, or -1 for no data */
} ui_model_t;

#define UI_DIRTY_SOC   (1u << 0)
#define UI_DIRTY_LOW   (1u << 1)
#define UI_DIRTY_VOLT  (1u << 2)
#define UI_DIRTY_ALL   0xFFFFFFFFu

typedef struct {
    void (*build)(lv_obj_t *scr);                           /* create widgets */
    void (*update)(const ui_model_t *m, uint32_t dirty);    /* apply changed values */
    void (*reset)(void);                                    /* forget widgets after delete */
} ui_style_ops_t;

extern const ui_style_ops_t ui_style_modern;
extern const ui_style_ops_t ui_style_classic;
extern const ui_style_ops_t ui_style_lcars;

/* "NN.N" or "--.-" */
void ui_format_volts(char *buf, size_t len, int32_t decivolts);

#ifdef __cplusplus
}
#endif
