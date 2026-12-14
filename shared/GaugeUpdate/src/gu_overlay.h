#pragma once

/* Progress screen, drawn over whichever display style is showing. Call only
 * from the LVGL thread. percent < 0 hides the bar. */

#ifdef __cplusplus
extern "C" {
#endif

void gu_overlay_show(const char *text, int percent);
void gu_overlay_hide(void);
void gu_overlay_draw_now(void);   /* before work that holds up the LVGL thread */

#ifdef __cplusplus
}
#endif
