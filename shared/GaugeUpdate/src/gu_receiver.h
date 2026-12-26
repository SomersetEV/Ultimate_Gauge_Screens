#pragma once

/* The gauge's side of the update protocol (gu_protocol.h). Plain C.
 *
 * Nothing here touches flash: the whole image is collected in memory first.
 * The caller does the slow work, in two states:
 *   GU_STATE_CHECKING    check r->buffer, then call gu_rx_checked()
 *   GU_STATE_INSTALLING  write the firmware and restart, or gu_rx_install_failed()
 * In those states the receiver leaves the buffer alone, so that work needs no
 * lock. All calls into the receiver itself must be serialised by the caller. */

#include "gu_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *(*alloc)(size_t size);
    void  (*release)(void *p);
    void  (*send)(uint16_t id, const uint8_t *data, uint8_t len);
} gu_rx_ops_t;

typedef struct {
    const gu_rx_ops_t *ops;
    uint8_t      target;
    gu_version_t version;
    uint32_t     max_size;      /* largest stream accepted */
    bool         unconfirmed;   /* set by the caller while on trial */
    uint8_t      state, error, session;
    bool         abort;         /* ABORT arrived while CHECKING */
    uint8_t     *buffer;        /* the stream: header, then compressed data */
    uint32_t     size, next;
    uint32_t     heard_ms;
} gu_rx_t;

void gu_rx_init(gu_rx_t *r, const gu_rx_ops_t *ops, uint8_t target, gu_version_t version, uint32_t max_size);

/* Feed every frame. Returns true if it belonged to the update protocol. */
bool gu_rx_frame(gu_rx_t *r, uint16_t id, const uint8_t *data, uint8_t len, uint32_t now_ms);

/* Call regularly: drops the transfer when the speedo goes silent. */
void gu_rx_tick(gu_rx_t *r, uint32_t now_ms);

void gu_rx_checked(gu_rx_t *r, uint8_t error, uint32_t now_ms);   /* GU_OK -> READY */
void gu_rx_install_failed(gu_rx_t *r, uint8_t error);

int gu_rx_percent(const gu_rx_t *r);

#ifdef __cplusplus
}
#endif
