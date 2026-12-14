#include "Arduino.h"
#include "CANBus_Driver.h"
#include <stdio.h>

void CANBus_Init(void) {

  // Configure TWAI (CAN)
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_GPIO, CAN_RX_GPIO, TWAI_MODE_NORMAL);
    g_config.rx_queue_len = 256;  // default is 5: too small for a busy bus, and a firmware update adds 2 frames per ms
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_500KBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();  // Accept all IDs
   /*
    twai_filter_config_t f_config = {
    .acceptance_code = ((uint32_t)0x55B) << 21,     // Shift ID to the MSB bits as expected by TWAI filter
    .acceptance_mask = 0xFFE00000,         // Mask to match all 11 bits of the standard ID
    .single_filter = true                   // Use single filter mode
};
 */
    // Install and start TWAI driver
    if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) {
        Serial.println("TWAI driver installed.");
    } else {
        Serial.println("Failed to install TWAI driver.");
        ESP.restart();        // reboot ESP32
        while (1);
    }

    if (twai_start() == ESP_OK) {
        Serial.println("TWAI driver started. Listening for messages...");
    } else {
        Serial.println("Failed to start TWAI driver.");
        ESP.restart();        // reboot ESP32
        while (1);
    }

   // ESP_ERROR_CHECK(twai_driver_install(&g_config, &t_config, &f_config));
   // ESP_ERROR_CHECK(twai_start());
}

// A node that sends can be forced off the bus by errors (a loose wire, a
// short). It then receives nothing either, and the driver leaves it like that.
#define RESTART_MS 5000    // the speedo alone sends something every second

static uint32_t s_restarts;

void CANBus_Recover(uint32_t quiet_ms) {
    static uint32_t restart_ms;
    twai_status_info_t st;
    if (twai_get_status_info(&st) != ESP_OK) return;
    if (st.state == TWAI_STATE_BUS_OFF) {
        s_restarts++;
        twai_initiate_recovery();      // ends in STOPPED
    } else if (st.state == TWAI_STATE_STOPPED) {
        twai_start();
    } else if (st.state == TWAI_STATE_RUNNING && quiet_ms >= RESTART_MS && millis() - restart_ms >= RESTART_MS) {
        restart_ms = millis();
        s_restarts++;
        twai_stop();                   // started again by the next call
    }
}

void CANBus_Report(uint32_t loops, uint32_t style_frame_ms) {
    twai_status_info_t st;
    if (twai_get_status_info(&st) != ESP_OK) return;
    Serial.printf("CAN state %d, restarts %lu, errors tx %lu rx %lu bus %lu, failed %lu, missed %lu, to send %lu; "
                  "loops %lu, style frame %lu ms ago\n",
                  (int)st.state, (unsigned long)s_restarts, (unsigned long)st.tx_error_counter,
                  (unsigned long)st.rx_error_counter, (unsigned long)st.bus_error_count,
                  (unsigned long)st.tx_failed_count, (unsigned long)(st.rx_missed_count + st.rx_overrun_count),
                  (unsigned long)st.msgs_to_tx, (unsigned long)loops, (unsigned long)(millis() - style_frame_ms));
}
