#pragma once

/* Where the display style comes from. Plain C with no LVGL or Arduino, so it
 * can be tested on a desktop (shared/GaugeStyle/test). The P4 speedo keeps
 * its own copy of the CAN numbers in main/tach_ui/ui_style.h: keep in step.
 *
 * The speedo is in charge. It takes the style from the phone app (BLE) and
 * from the IN3 button, and sends the result in the style frame. With no
 * style frame on the bus, each gauge steps on the IN3 button by itself. */

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Style frame, sent by the P4 speedo ----
 * Byte 0 is the style number, sent on every change and once a second. It is
 * absolute, so a screen that missed a change is right again on the next
 * frame. Numbers >= the style count are ignored. */
#define GS_STYLE_CAN_ID          0x7F3
#define GS_STYLE_CAN_BYTE        0
#define GS_STYLE_CAN_TIMEOUT_MS  3000

/* ---- Startup ----
 * The speedo sends its first style frame as its startup sweep begins. The
 * gauges stay dark until then, so all the screens sweep together. With no
 * speedo they start by themselves at GS_START_FALLBACK_MS. The sweep times
 * match the speedo's (STARTUP_TICKS in its main.c). */
#define GS_START_FALLBACK_MS     5800
#define GS_START_FADE_MS         300
#define GS_SWEEP_UP_MS           1500
#define GS_SWEEP_DOWN_MS         1500

/* ---- Style button ----
 * A push button on the light ECU's IN3 input. The light ECU reports it in
 * its status frame (0x310, sent every 50 ms by default): byte 0 is the
 * digital input mask, IN3 = bit 2. Each press (a 0 -> 1 change) means "next
 * style". A press within GS_STYLE_BTN_LOCKOUT_MS of the last one is ignored,
 * because the light ECU does not debounce its inputs. */
#define GS_STYLE_BTN_CAN_ID      0x310
#define GS_STYLE_BTN_BYTE        0
#define GS_STYLE_BTN_MASK        0x04
#define GS_STYLE_BTN_LOCKOUT_MS  250

typedef struct {
    bool     known;     /* false until the first frame */
    bool     down;
    uint32_t last_ms;   /* time of the last counted press */
    bool     pressed_before;
} gs_button_t;

/* Feed every light ECU status frame. Returns true once per press. The first
 * frame only sets the starting state, so a button held at power-up does
 * nothing. */
bool gs_button_pressed(gs_button_t *b, const uint8_t *data, uint32_t now_ms);

/* The style to show now.
 *   current    the style on screen
 *   count      number of styles
 *   steps      button presses since the last call
 *   seen       a valid style frame has arrived since power-up
 *   frame      its style number
 *   frame_ms   when it arrived
 * While the style frame is fresh it decides and the presses are dropped,
 * because the speedo has already acted on them. */
uint8_t gs_style_resolve(uint8_t current, uint8_t count, uint8_t steps,
                         bool seen, uint8_t frame, uint32_t frame_ms, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
