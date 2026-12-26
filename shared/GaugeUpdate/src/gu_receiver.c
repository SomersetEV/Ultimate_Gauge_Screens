#include "gu_receiver.h"
#include <string.h>

void gu_rx_init(gu_rx_t *r, const gu_rx_ops_t *ops, uint8_t target, gu_version_t version, uint32_t max_size) {
    memset(r, 0, sizeof(*r));
    r->ops      = ops;
    r->target   = target;
    r->version  = version;
    r->max_size = max_size;
}

static void drop(gu_rx_t *r, uint8_t error) {
    if (r->buffer) r->ops->release(r->buffer);
    r->buffer = NULL;
    r->size = r->next = 0;
    r->abort = false;
    r->state = GU_STATE_IDLE;
    r->error = error;
}

static void reply(gu_rx_t *r, const uint8_t data[8]) {
    r->ops->send((uint16_t)(GU_ID_REPLY_BASE + r->target), data, 8);
}

static void send_version(gu_rx_t *r) {
    uint8_t d[8] = {
        GU_REPLY_VERSION, GU_PROTOCOL, (uint8_t)(r->state | (r->unconfirmed ? GU_UNCONFIRMED : 0)),
        r->version.major, r->version.minor, (uint8_t)r->version.patch, (uint8_t)(r->version.patch >> 8),
        r->error,
    };
    reply(r, d);
}

static void send_ack(gu_rx_t *r, uint8_t session, uint8_t error) {
    uint8_t d[8] = { GU_REPLY_ACK, session, r->state, error };
    gu_put_u32(d + 4, r->next);
    reply(r, d);
}

static void start(gu_rx_t *r, uint8_t session, uint8_t protocol, uint32_t size) {
    bool busy = r->state == GU_STATE_CHECKING || r->state == GU_STATE_INSTALLING;
    bool same = r->state != GU_STATE_IDLE && r->session == session && r->size == size;
    if (!same && !busy) {
        drop(r, GU_OK);
        r->session = session;
        if (protocol != GU_PROTOCOL) {
            r->error = GU_ERR_PROTOCOL;
        } else if (size <= GU_HEADER_SIZE || size > r->max_size) {
            r->error = GU_ERR_SIZE;
        } else if (!(r->buffer = (uint8_t *)r->ops->alloc(size))) {
            r->error = GU_ERR_NO_MEMORY;
        } else {
            r->size  = size;
            r->state = GU_STATE_RECEIVING;
        }
    }
    /* A repeated START is answered without starting again: its reply was lost. */
    send_ack(r, r->session, r->error);
}

static void command(gu_rx_t *r, const uint8_t *d, uint8_t len) {
    if (len < 3 || (d[1] != r->target && d[1] != GU_TARGET_ALL)) return;
    uint8_t session = d[2];
    bool    ours    = session == r->session && r->state != GU_STATE_IDLE;

    switch (d[0]) {
        case GU_CMD_QUERY:
            send_version(r);
            break;
        case GU_CMD_START:
            if (len == 8 && session != 0) start(r, session, d[3], gu_get_u32(d + 4));
            break;
        case GU_CMD_SYNC:
            /* After a failure the session is kept, so this repeats the reason. */
            if (session == r->session && session != 0) send_ack(r, session, r->error);
            else                                       send_ack(r, session, GU_ERR_NO_SESSION);
            break;
        case GU_CMD_APPLY:
            if (!ours) break;
            if (r->state == GU_STATE_READY) r->state = GU_STATE_INSTALLING;
            send_ack(r, session, r->error);
            break;
        case GU_CMD_ABORT:
            if (!ours) break;
            if (r->state == GU_STATE_CHECKING) r->abort = true;
            else if (r->state != GU_STATE_INSTALLING) drop(r, GU_OK);
            break;
        default:
            break;
    }
}

static void data(gu_rx_t *r, const uint8_t *d, uint8_t len) {
    if (r->state != GU_STATE_RECEIVING) return;
    uint32_t left = r->size - r->next;
    uint8_t  want = (uint8_t)(left < GU_FRAME_BYTES ? left : GU_FRAME_BYTES);
    /* Anything else follows a lost frame, or is a repeat. Either way the
     * speedo asks (SYNC) when its block isn't acknowledged. */
    if (len != want + 1 || d[0] != gu_sequence(r->next)) return;

    memcpy(r->buffer + r->next, d + 1, want);
    r->next += want;
    if (r->next == r->size) r->state = GU_STATE_CHECKING;
    if (r->next == r->size || r->next % GU_BLOCK_BYTES == 0) send_ack(r, r->session, GU_OK);
}

bool gu_rx_frame(gu_rx_t *r, uint16_t id, const uint8_t *d, uint8_t len, uint32_t now_ms) {
    if (id == GU_ID_COMMAND) {
        r->heard_ms = now_ms;
        command(r, d, len);
        return true;
    }
    if (id == GU_ID_DATA) {          /* also while another gauge is receiving */
        r->heard_ms = now_ms;
        if (len > 1) data(r, d, len);
        return true;
    }
    return false;
}

void gu_rx_tick(gu_rx_t *r, uint32_t now_ms) {
    if ((r->state == GU_STATE_RECEIVING || r->state == GU_STATE_READY) &&
        now_ms - r->heard_ms > GU_SILENCE_MS) {
        drop(r, GU_ERR_NO_SESSION);
    }
}

void gu_rx_checked(gu_rx_t *r, uint8_t error, uint32_t now_ms) {
    if (r->state != GU_STATE_CHECKING) return;
    if (r->abort) {
        drop(r, GU_OK);
    } else if (error != GU_OK) {
        drop(r, error);
    } else {
        r->state    = GU_STATE_READY;
        r->heard_ms = now_ms;
    }
}

void gu_rx_install_failed(gu_rx_t *r, uint8_t error) {
    if (r->state == GU_STATE_INSTALLING) drop(r, error);
}

int gu_rx_percent(const gu_rx_t *r) {
    return r->size ? (int)((uint64_t)r->next * 100 / r->size) : 0;
}
