#include "gs_style_input.h"

bool gs_button_pressed(gs_button_t *b, const uint8_t *data, uint32_t now_ms) {
    bool down  = (data[GS_STYLE_BTN_BYTE] & GS_STYLE_BTN_MASK) != 0;
    bool press = b->known && down && !b->down &&
                 (!b->pressed_before || now_ms - b->last_ms >= GS_STYLE_BTN_LOCKOUT_MS);
    if (press) {
        b->last_ms        = now_ms;
        b->pressed_before = true;
    }
    b->known = true;
    b->down  = down;
    return press;
}

uint8_t gs_style_resolve(uint8_t current, uint8_t count, uint8_t steps,
                         bool seen, uint8_t frame, uint32_t frame_ms, uint32_t now_ms) {
    /* Signed: the CAN task can stamp a frame just after now_ms was read. */
    bool fresh = seen && (int32_t)(now_ms - frame_ms) <= GS_STYLE_CAN_TIMEOUT_MS;
    if (fresh && frame < count) return frame;
    return (uint8_t)((current + steps) % count);
}
