/* Desktop test for the update protocol: the real sender and three real
 * receivers on a simulated bus that loses and delays frames. From the repo root:
 *   gcc -Wall -Wextra -Ishared/GaugeUpdate/src shared/GaugeUpdate/test/test_update.c \
 *       shared/GaugeUpdate/src/gu_{protocol,receiver,sender}.c -o test_update && ./test_update */
#include "gu_protocol.h"
#include "gu_receiver.h"
#include "gu_sender.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int s_failed;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); s_failed++; } } while (0)

/* ---- Bus ---- */
typedef struct { uint16_t id; uint8_t len, d[8]; uint32_t due; } frame_t;
enum { QUEUE = 4096 };
static frame_t  s_bus[QUEUE];
static unsigned s_head, s_tail;
static uint32_t s_now;
static int      s_loss;          /* frames lost, per 10000 */
static int      s_delay;         /* up to this many ms; order is kept, as on CAN */
static unsigned s_data_frames;
static int      s_queue_room;    /* sender's transmit queue, refilled each ms */

static void bus_put(uint16_t id, const uint8_t *d, uint8_t len) {
    if (rand() % 10000 < s_loss) return;
    frame_t *f = &s_bus[s_head++ % QUEUE];
    f->id = id; f->len = len; memcpy(f->d, d, len);
    f->due = s_now + (s_delay ? (uint32_t)(rand() % (s_delay + 1)) : 0);
}
static bool speedo_send(uint16_t id, const uint8_t *d, uint8_t len) {
    if (s_queue_room <= 0) return false;
    s_queue_room--;
    if (id == GU_ID_DATA) s_data_frames++;
    bus_put(id, d, len);
    return true;
}
static void gauge_send(uint16_t id, const uint8_t *d, uint8_t len) { bus_put(id, d, len); }

/* ---- Gauges ---- */
static int  s_allocated;
static bool s_no_memory;
static void *test_alloc(size_t n) { if (s_no_memory) return NULL; s_allocated++; return malloc(n); }
static void test_free(void *p) { s_allocated--; free(p); }
static const gu_rx_ops_t OPS = { test_alloc, test_free, gauge_send };

typedef struct {
    gu_rx_t  rx;
    bool     present;
    uint32_t busy_until;         /* checking, installing or restarting */
    bool     restarting;
    gu_version_t next_version;
    int      bad_check, bad_install;   /* error to give, 0 = none */
    bool     rolls_back;
    bool     image_ok;           /* what arrived was what was sent */
    uint32_t confirm_at;
} gauge_t;
static gauge_t s_g[4];
static gu_tx_t s_tx;
static uint8_t s_header[4][GU_HEADER_SIZE];
static uint8_t *s_payload[4];
static const gu_version_t OLD = { 1, 0, 0 }, NEW = { 1, 2, 300 };

static void make_header(uint8_t *h, uint8_t target, uint32_t comp) {
    memset(h, 0, GU_HEADER_SIZE);
    memcpy(h, "GUIM", 4);
    h[4] = target; h[5] = GU_HEADER_FORMAT;
    h[6] = (uint8_t)NEW.patch; h[7] = (uint8_t)(NEW.patch >> 8);
    gu_put_u32(h + 12, comp * 2); gu_put_u32(h + 16, comp);
    h[84] = NEW.major; h[85] = NEW.minor;
}

static void setup(const uint32_t sizes[4]) {
    for (int i = 1; i <= 3; i++) if (s_g[i].rx.buffer) test_free(s_g[i].rx.buffer);
    memset(s_g, 0, sizeof(s_g));
    s_head = s_tail = 0;
    s_loss = s_delay = 0;
    s_data_frames = 0;
    s_no_memory = false;
    gu_tx_init(&s_tx, speedo_send);
    for (int i = 1; i <= 3; i++) {
        gu_rx_init(&s_g[i].rx, &OPS, (uint8_t)i, OLD, 1u << 20);
        s_g[i].present = true;
        free(s_payload[i]);
        s_payload[i] = malloc(sizes[i] + 1);
        for (uint32_t b = 0; b < sizes[i]; b++) s_payload[i][b] = (uint8_t)rand();
        make_header(s_header[i], (uint8_t)i, sizes[i]);
        CHECK(gu_tx_add(&s_tx, s_header[i], s_payload[i]));
    }
}

static void gauge_loop(int i) {
    gauge_t *g = &s_g[i];
    if (!g->present) return;
    gu_rx_tick(&g->rx, s_now);
    if (g->restarting) {
        if (s_now < g->busy_until) return;
        bool back = g->rolls_back && g->rx.unconfirmed == false && g->confirm_at == 0;
        gu_rx_init(&g->rx, &OPS, (uint8_t)i, g->next_version, 1u << 20);
        g->restarting = false;
        if (back) {                          /* on trial, then back to the old one */
            g->rx.unconfirmed = true;
            g->confirm_at = s_now + 60000;
        } else if (g->rolls_back) {
            g->rx.version = OLD;
            g->rx.error = GU_ERR_ROLLED_BACK;
        } else {
            g->rx.unconfirmed = true;
            g->confirm_at = s_now + 1500;
        }
        return;
    }
    if (g->rx.unconfirmed && s_now >= g->confirm_at) {
        if (g->rolls_back) { g->rx.unconfirmed = false; g->restarting = true; g->busy_until = s_now + 6000; return; }
        g->rx.unconfirmed = false;
    }
    if (g->rx.state == GU_STATE_CHECKING) {
        if (!g->busy_until) g->busy_until = s_now + 900;
        if (s_now < g->busy_until) return;
        g->busy_until = 0;
        g->image_ok = g->rx.size == s_tx.gauge[i].size &&
                      memcmp(g->rx.buffer, s_header[i], GU_HEADER_SIZE) == 0 &&
                      memcmp(g->rx.buffer + GU_HEADER_SIZE, s_payload[i], g->rx.size - GU_HEADER_SIZE) == 0;
        gu_rx_checked(&g->rx, (uint8_t)g->bad_check, s_now);
    } else if (g->rx.state == GU_STATE_INSTALLING) {
        if (!g->busy_until) g->busy_until = s_now + 9000;
        if (s_now < g->busy_until) return;
        g->busy_until = 0;
        if (g->bad_install) { gu_rx_install_failed(&g->rx, (uint8_t)g->bad_install); return; }
        test_free(g->rx.buffer);
        g->rx.buffer = NULL;
        g->next_version = NEW;
        g->restarting = true;
        g->busy_until = s_now + 6500;
    }
}

static void tick(void) {
    s_now++;
    s_queue_room = 30;
    gu_tx_poll(&s_tx, s_now, 2);
    while (s_tail != s_head && (int32_t)(s_now - s_bus[s_tail % QUEUE].due) >= 0) {
        frame_t f = s_bus[s_tail++ % QUEUE];
        for (int i = 1; i <= 3; i++)
            if (s_g[i].present && !s_g[i].restarting) gu_rx_frame(&s_g[i].rx, f.id, f.d, f.len, s_now);
        gu_tx_frame(&s_tx, f.id, f.d, f.len, s_now);
    }
    for (int i = 1; i <= 3; i++) gauge_loop(i);
}
static uint32_t run(uint32_t limit_ms) {
    uint32_t start = s_now;
    while (gu_tx_busy(&s_tx) && s_now - start < limit_ms) tick();
    return s_now - start;
}
static void settle(uint32_t ms) { while (ms--) tick(); }

static void check_unchanged(void) {
    for (int i = 1; i <= 3; i++) {
        CHECK(gu_version_equal(s_g[i].rx.version, OLD));
        CHECK(s_g[i].rx.state == GU_STATE_IDLE);
        CHECK(!s_g[i].restarting);
    }
    CHECK(s_allocated == 0);
}

/* ---- Tests ---- */
static void test_clean(void) {
    const uint32_t sizes[4] = { 0, 457716, 474208, 439630 };     /* the real ones */
    setup(sizes);
    gu_tx_start(&s_tx, 7, s_now);
    uint32_t ms = run(400000);
    CHECK(s_tx.phase == GU_TX_DONE);
    for (int i = 1; i <= 3; i++) {
        CHECK(s_g[i].image_ok);
        CHECK(gu_version_equal(s_g[i].rx.version, NEW));
        CHECK(s_tx.gauge[i].error == GU_OK);
        CHECK(gu_tx_percent(&s_tx, (uint8_t)i) == 100);
    }
    CHECK(s_allocated == 0);
    unsigned least = 0;
    for (int i = 1; i <= 3; i++) least += (sizes[i] + GU_HEADER_SIZE + 6) / 7;
    CHECK(s_data_frames == least);                               /* nothing sent twice */
    printf("  real sizes, clean bus: %.0f s, %u data frames\n", ms / 1000.0, s_data_frames);
}

static void test_lossy(void) {
    for (int round = 0; round < 200; round++) {
        srand((unsigned)round + 1);
        uint32_t sizes[4] = { 0 };
        for (int i = 1; i <= 3; i++) sizes[i] = 1 + (uint32_t)rand() % 6000;
        if (round < 8) sizes[1] = GU_BLOCK_BYTES * 2 - GU_HEADER_SIZE + (uint32_t)round - 4;  /* around a block edge */
        setup(sizes);
        s_loss  = round % 4 * 150;                               /* up to 4.5 % */
        s_delay = round % 5 * 10;                                /* up to 40 ms: past the SYNC interval */
        gu_tx_start(&s_tx, (uint8_t)(round % 255 + 1), s_now);
        run(400000);
        CHECK(s_tx.phase == GU_TX_DONE);
        for (int i = 1; i <= 3; i++) CHECK(s_g[i].image_ok && gu_version_equal(s_g[i].rx.version, NEW));
        CHECK(s_allocated == 0);
    }
}

static const uint32_t SMALL[4] = { 0, 20000, 20000, 20000 };

static void test_missing_gauge(void) {
    setup(SMALL);
    s_g[2].present = false;
    gu_tx_start(&s_tx, 9, s_now);
    run(10000);
    CHECK(s_tx.phase == GU_TX_FAILED);
    CHECK(s_tx.gauge[2].error == GU_ERR_NO_REPLY && s_tx.gauge[1].error == GU_OK);
    CHECK(s_data_frames == 0);
    check_unchanged();
    /* then without it */
    gu_tx_clear(&s_tx);
    gu_tx_add(&s_tx, s_header[1], s_payload[1]);
    gu_tx_add(&s_tx, s_header[3], s_payload[3]);
    gu_tx_start(&s_tx, 10, s_now);
    run(100000);
    CHECK(s_tx.phase == GU_TX_DONE);
    CHECK(gu_version_equal(s_g[1].rx.version, NEW) && gu_version_equal(s_g[3].rx.version, NEW));
}

static void test_unplugged(void) {
    setup(SMALL);
    gu_tx_start(&s_tx, 11, s_now);
    while (!(s_tx.current == 2 && s_tx.gauge[2].acked > 5000)) tick();
    CHECK(s_g[1].rx.state == GU_STATE_READY);
    s_loss = 10000;                                              /* bus cut */
    run(10000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[2].error == GU_ERR_NO_REPLY);
    settle(GU_SILENCE_MS + 100);                                 /* nobody heard ABORT */
    check_unchanged();
    /* plugged back in: a fresh try works */
    s_loss = 0;
    uint8_t *h[4] = { 0, s_header[1], s_header[2], s_header[3] };
    gu_tx_clear(&s_tx);
    for (int i = 1; i <= 3; i++) gu_tx_add(&s_tx, h[i], s_payload[i]);
    gu_tx_start(&s_tx, 12, s_now);
    run(100000);
    CHECK(s_tx.phase == GU_TX_DONE);
}

static void test_gauge_restarts_mid_transfer(void) {
    setup(SMALL);
    gu_tx_start(&s_tx, 13, s_now);
    while (s_tx.gauge[1].acked < 5000) tick();
    test_free(s_g[1].rx.buffer);
    gu_rx_init(&s_g[1].rx, &OPS, 1, OLD, 1u << 20);
    run(10000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[1].error == GU_ERR_NO_SESSION);
    settle(100);
    check_unchanged();
}

static void test_abort(void) {
    setup(SMALL);
    gu_tx_start(&s_tx, 14, s_now);
    while (s_g[1].rx.state != GU_STATE_CHECKING) tick();
    CHECK(gu_tx_abort(&s_tx));
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[1].error == GU_ERR_ABORTED);
    settle(1500);                                                /* the check finishes, then it drops */
    check_unchanged();

    setup(SMALL);
    gu_tx_start(&s_tx, 15, s_now);
    while (s_tx.phase != GU_TX_WAITING) tick();
    CHECK(!gu_tx_abort(&s_tx));                                  /* too late: carries on */
    uint8_t late[3] = { GU_CMD_ABORT, GU_TARGET_ALL, 15 };
    bus_put(GU_ID_COMMAND, late, 3);
    run(100000);
    CHECK(s_tx.phase == GU_TX_DONE);
}

static void test_gauge_errors(void) {
    setup(SMALL);
    s_g[3].bad_check = GU_ERR_HASH;                              /* last one: the others are READY */
    gu_tx_start(&s_tx, 16, s_now);
    run(100000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[3].error == GU_ERR_HASH);
    settle(100);
    check_unchanged();

    setup(SMALL);
    s_no_memory = true;
    gu_tx_start(&s_tx, 17, s_now);
    run(10000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[1].error == GU_ERR_NO_MEMORY);
    check_unchanged();

    const uint32_t big[4] = { 0, (1u << 20) + 1, 10, 10 };
    setup(big);
    gu_tx_start(&s_tx, 18, s_now);
    run(10000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[1].error == GU_ERR_SIZE);

    setup(SMALL);
    s_g[2].bad_install = GU_ERR_FLASH;
    gu_tx_start(&s_tx, 19, s_now);
    run(200000);
    CHECK(s_tx.phase == GU_TX_FAILED);
    CHECK(s_tx.gauge[1].error == GU_OK && s_tx.gauge[2].error == GU_ERR_FLASH && s_tx.gauge[3].error == GU_OK);
    CHECK(gu_version_equal(s_g[1].rx.version, NEW) && gu_version_equal(s_g[2].rx.version, OLD));

    setup(SMALL);
    s_g[1].rolls_back = true;
    gu_tx_start(&s_tx, 20, s_now);
    run(200000);
    CHECK(s_tx.phase == GU_TX_FAILED && s_tx.gauge[1].error == GU_ERR_ROLLED_BACK);
    CHECK(s_tx.gauge[2].error == GU_OK && s_tx.gauge[3].error == GU_OK);
}

static void test_stray_frames(void) {
    setup(SMALL);
    const uint8_t apply[3] = { GU_CMD_APPLY, GU_TARGET_ALL, 0 }, shorty[1] = { GU_CMD_START };
    const uint8_t zero[8] = { GU_CMD_START, 1, 0, GU_PROTOCOL, 0, 1, 0, 0 };
    const uint8_t junk[8] = { 0 };
    gu_rx_t *r = &s_g[1].rx;
    CHECK(gu_rx_frame(r, GU_ID_COMMAND, apply, 3, s_now));       /* session 0 with nothing received */
    CHECK(gu_rx_frame(r, GU_ID_COMMAND, shorty, 1, s_now));
    CHECK(gu_rx_frame(r, GU_ID_COMMAND, zero, 8, s_now));
    CHECK(gu_rx_frame(r, GU_ID_DATA, junk, 8, s_now));
    CHECK(gu_rx_frame(r, GU_ID_DATA, junk, 0, s_now));
    CHECK(!gu_rx_frame(r, 0x7F3, junk, 1, s_now));
    CHECK(r->state == GU_STATE_IDLE && s_allocated == 0);
    /* APPLY while still receiving must not install */
    uint8_t start[8] = { GU_CMD_START, 1, 5, GU_PROTOCOL, 0, 2, 0, 0 }, early[3] = { GU_CMD_APPLY, GU_TARGET_ALL, 5 };
    gu_rx_frame(r, GU_ID_COMMAND, start, 8, s_now);
    CHECK(r->state == GU_STATE_RECEIVING);
    gu_rx_frame(r, GU_ID_COMMAND, early, 3, s_now);
    CHECK(r->state == GU_STATE_RECEIVING);
    /* and another session can't install what this one loads */
    r->state = GU_STATE_READY;
    early[2] = 6;
    gu_rx_frame(r, GU_ID_COMMAND, early, 3, s_now);
    CHECK(r->state == GU_STATE_READY);
}

static void test_marker(void) {
    uint8_t t; gu_version_t v;
    CHECK(gu_marker_parse("SEVFW:POWER:1.2.300", &t, &v) && t == GU_POWER && gu_version_equal(v, NEW));
    CHECK(gu_marker_parse("SEVFW:SPEEDO:0.0.1", &t, &v) && t == GU_SPEEDO);
    CHECK(!gu_marker_parse("SEVFW:POWER:1.2", &t, &v));
    CHECK(!gu_marker_parse("SEVFW:POWER:1.2.3x", &t, &v));
    CHECK(!gu_marker_parse("SEVFW:POWER:256.0.0", &t, &v));
    CHECK(!gu_marker_parse("SEVFW:OTHER:1.2.3", &t, &v));
    uint8_t image[200] = { 0 };
    memcpy(image + 10, "SEVFW:", 6);                             /* the bare prefix, as in this code */
    memcpy(image + 50, "SEVFW:SOC:2.0.0", 16);
    CHECK(gu_marker_in_image(image, sizeof(image), GU_SOC));
    CHECK(!gu_marker_in_image(image, sizeof(image), GU_POWER));
    CHECK(!gu_marker_in_image(image, 30, GU_SOC));
}

int main(void) {
    test_marker();
    test_stray_frames();
    test_clean();
    test_lossy();
    test_missing_gauge();
    test_unplugged();
    test_gauge_restarts_mid_transfer();
    test_abort();
    test_gauge_errors();
    printf(s_failed ? "%d checks FAILED\n" : "all passed\n", s_failed);
    return s_failed != 0;
}
