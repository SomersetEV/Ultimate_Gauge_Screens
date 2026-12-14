#pragma once

/* Firmware update over CAN, gauge side: connects the receiver
 * (gu_receiver.h) to the ESP32-S3's memory, flash, CAN driver and screen.
 *
 * The image is collected, checked and decompressed in PSRAM while the gauge
 * keeps running. Flash is written only after the speedo says APPLY, with the
 * backlight off, because flash writes stall the display.
 *
 * New firmware runs on trial. It is kept once the gauge has run for a few
 * seconds and has heard the speedo on CAN. If that doesn't happen within
 * GU_TRIAL_MS, or it restarts before then, the gauge goes back to the old one. */

#include <stdint.h>
#include <stdbool.h>
#include "driver/twai.h"

#define GU_TRIAL_MS  60000

/* `marker` is "SEVFW:<NAME>:<major>.<minor>.<patch>" (gu_protocol.h). Call
 * after the screen is built and before the CAN task starts. */
void gu_begin(const char *marker);

/* Call for every standard data frame, in the CAN task. Returns true if the
 * frame belonged to the update. */
bool gu_can_frame(const twai_message_t *msg);

/* Call from loop(). Does the slow work, and blocks for about 10 s while
 * installing. */
void gu_loop(uint32_t now);

/* True from just before flash is written: turn the backlight off. */
bool gu_installing(void);
