#pragma once
#include "driver/twai.h"

#define CAN_TX_GPIO     (gpio_num_t)5
#define CAN_RX_GPIO     (gpio_num_t)4

#define CANBUS_SPEED    500000   // 500kbps

void CANBus_Init();

// Call when nothing has been received for quiet_ms. Puts the gauge back on the
// bus if errors have forced it off, and starts CAN afresh after a long silence.
void CANBus_Recover(uint32_t quiet_ms);

// One line on USB about the bus and the main loop, to find faults with.
void CANBus_Report(uint32_t loops, uint32_t style_frame_ms);
