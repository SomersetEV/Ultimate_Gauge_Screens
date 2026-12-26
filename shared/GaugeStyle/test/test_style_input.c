/* Desktop test for gs_style_input. From the repo root:
 *   gcc -Wall -Wextra -Ishared/GaugeStyle/src shared/GaugeStyle/test/test_style_input.c \
 *       shared/GaugeStyle/src/gs_style_input.c -o test_style_input && ./test_style_input */
#include "gs_style_input.h"
#include <stdio.h>

static int s_failed;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); s_failed++; } } while (0)

static const uint8_t UP[1] = { 0x01 }, DOWN[1] = { 0x05 };   /* sidelights on in both */

static void test_button(void) {
    gs_button_t b = { 0 };
    CHECK(!gs_button_pressed(&b, UP, 0));
    CHECK(gs_button_pressed(&b, DOWN, 50));      /* counts even just after power-up */
    CHECK(!gs_button_pressed(&b, DOWN, 100));    /* held: once only */
    CHECK(!gs_button_pressed(&b, DOWN, 5000));
    CHECK(!gs_button_pressed(&b, UP, 5050));
    CHECK(gs_button_pressed(&b, DOWN, 5100));
    CHECK(!gs_button_pressed(&b, UP, 5150));     /* bounce inside the lockout */
    CHECK(!gs_button_pressed(&b, DOWN, 5200));
    CHECK(!gs_button_pressed(&b, UP, 5250));
    CHECK(gs_button_pressed(&b, DOWN, 5350));    /* 250 ms after the last press */

    gs_button_t held = { 0 };                    /* held at power-up: not a press */
    CHECK(!gs_button_pressed(&held, DOWN, 1000));
    CHECK(!gs_button_pressed(&held, DOWN, 1050));
    CHECK(!gs_button_pressed(&held, UP, 1100));
    CHECK(gs_button_pressed(&held, DOWN, 1500));

    gs_button_t wrap = { 0 };                    /* millis() wraps */
    gs_button_pressed(&wrap, UP, 0xFFFFFF00u);
    CHECK(gs_button_pressed(&wrap, DOWN, 0xFFFFFFF0u));
    gs_button_pressed(&wrap, UP, 0xFFFFFFFFu);
    CHECK(!gs_button_pressed(&wrap, DOWN, 10));  /* 26 ms later */
    gs_button_pressed(&wrap, UP, 100);
    CHECK(gs_button_pressed(&wrap, DOWN, 300));
}

static void test_resolve(void) {
    const uint8_t N = 3;
    /* No speedo: step on the button */
    CHECK(gs_style_resolve(0, N, 0, false, 0, 0, 1000) == 0);
    CHECK(gs_style_resolve(0, N, 1, false, 0, 0, 1000) == 1);
    CHECK(gs_style_resolve(2, N, 1, false, 0, 0, 1000) == 0);
    CHECK(gs_style_resolve(1, N, 5, false, 0, 0, 1000) == 0);
    /* Fresh frame decides, and the press is dropped */
    CHECK(gs_style_resolve(0, N, 0, true, 2, 1000, 1500) == 2);
    CHECK(gs_style_resolve(0, N, 1, true, 2, 1000, 1500) == 2);
    CHECK(gs_style_resolve(1, N, 1, true, 1, 1000, 1500) == 1);
    /* Timeout edge, then the button again from the style on screen */
    CHECK(gs_style_resolve(0, N, 1, true, 2, 1000, 4000) == 2);
    CHECK(gs_style_resolve(2, N, 0, true, 2, 1000, 4001) == 2);
    CHECK(gs_style_resolve(2, N, 1, true, 2, 1000, 4001) == 0);
    /* Speedo comes back with its own style */
    CHECK(gs_style_resolve(0, N, 0, true, 1, 9000, 9001) == 1);
    /* Out of range is ignored */
    CHECK(gs_style_resolve(1, N, 0, true, 3, 1000, 1500) == 1);
    CHECK(gs_style_resolve(1, N, 1, true, 0xFF, 1000, 1500) == 2);
    /* Frame stamped just after now was read, and the clock wrapping */
    CHECK(gs_style_resolve(0, N, 0, true, 2, 1001, 1000) == 2);
    CHECK(gs_style_resolve(0, N, 0, true, 2, 0xFFFFFFF0u, 100) == 2);
}

int main(void) {
    test_button();
    test_resolve();
    if (!s_failed) printf("all passed\n");
    return s_failed != 0;
}
