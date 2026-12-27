/* SOC gauge - ESP32-S3 2.1" Ultimate Gauge Board                  */
/* Based on the driver setup by Andy Valentine - Garage Tinkering  */
/*                                                                 */
/* Shows state of charge (0x355) and system voltage (0x802).       */

#include <Arduino.h>
#include "CANBus_Driver.h"
#include "LVGL_Driver.h"
#include "I2C_Driver.h"

#include "esp_system.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <Preferences.h>

#include "gauge_update.h"
#include "ui/ui.h"

#define TAG "TWAI"

// This screen and its firmware version, for updates over CAN (shared/GaugeUpdate).
// Raise the version for every release. The format is fixed: tools read it from
// the finished firmware.
#define FW_MARKER "SEVFW:SOC:1.0.4"

// Set to 1 to cycle the display styles every STYLE_CYCLE_MS on the bench
// (no style button needed). The style is not saved while this is on.
#define DEBUG_STYLE_CYCLE 0
#define STYLE_CYCLE_MS    5000

// Set to 1 to print decoded CAN values to Serial (slows the CAN task)
#define DEBUG_CAN 0

// Backlight levels (see Set_Backlight for scaling)
#define BL_NORMAL  50
#define BL_DIM     25

// SOC below this shows the arc in red
#define SOC_LOW_PCT 20

// ---- CAN sources shared by all screens ----
// Light ECU status frame (statid): byte 0 bit 0 = side lights (IN1)
#define LIGHTECU_STATUS_ID     0x310
#define LIGHTECU_SIDELIGHT_BIT 0x01
// FOCCCI charge port frame (ZombieVerter-written map): byte 3 = PortState,
// 3 = ChargingAC, 4 = ChargingDC
#define FOCCCI_PORT_ID         0x357
#define FOCCCI_PORTSTATE_BYTE  3

// ---- Timeouts: a value older than this is shown as no data ----
#define SIDELIGHT_TIMEOUT_MS   1000
#define CHARGE_TIMEOUT_MS      2000
#define REFRESH_MS             100    // loop re-evaluates timeouts this often
#define BMS_TIMEOUT_MS         3000   // canbridge 0x355
#define SYSV_TIMEOUT_MS        2000   // Zombie CAN map 0x802

// ---- Values written by the CAN task, read by loop() ----
volatile int32_t g_soc          = 0;      // %
volatile float   g_sys_voltage  = 0.0f;   // V
volatile bool g_sidelights_on   = false;  // light ECU 0x310
volatile bool data_ready        = false;  // New incoming data
volatile uint8_t  g_style_presses = 0;      // style button presses (light ECU IN3), counted by the CAN task
volatile uint8_t  g_style_frame   = 0;      // style number from the speedo (GS_STYLE_CAN_ID)
volatile uint32_t g_style_ms      = 0;      // when it arrived
volatile bool     g_style_seen    = false;
// This screen stays lit while charging, so it does not listen to FOCCCI.

// Arrival time of each value, for the timeouts
volatile uint32_t g_soc_ms = 0, g_sysv_ms = 0, g_side_ms = 0;
volatile bool     g_soc_seen = false, g_sysv_seen = false, g_side_seen = false;

// ---- loop()-only state ----
bool     g_started   = false;   // the backlight fade and sweep have begun
uint32_t g_start_ms  = 0;
bool     g_fade_done = false;

enum SweepState { SWEEP_IDLE, SWEEP_UP, SWEEP_DOWN, SWEEP_DONE };
SweepState g_sweep_state    = SWEEP_IDLE;
uint32_t   g_sweep_start_ms = 0;


void Drivers_Init(void) {
  I2C_Init();

  Serial.println("Scanning for TCA9554...");
  bool found = false;
  for (int attempt = 0; attempt < 10; attempt++) {
    if (I2C_ScanAddress(0x20)) { // 0x20 is default for TCA9554
      found = true;
      break;
    }
    delay(50);
  }

  if (!found) {
    Serial.println("TCA9554 not detected! Skipping expander init.");
  } else {
    TCA9554PWR_Init(0x00);
  }
  LCD_Init();
  Lvgl_Init();
}

// A value counts only while its frame keeps arriving.
static inline bool Fresh(bool seen, uint32_t stamp, uint32_t timeout, uint32_t now) {
  return seen && (now - stamp) <= timeout;
}

static void Stamp(volatile bool &seen, volatile uint32_t &stamp) {
  stamp = millis();
  seen  = true;
}

static bool Sidelights(uint32_t now) {
  return g_sidelights_on && Fresh(g_side_seen, g_side_ms, SIDELIGHT_TIMEOUT_MS, now);
}

// ---------------- CAN decoding (runs in the CAN task) ----------------

// 0x355: bytes 0+1, uint16 little-endian, scale 1 -> SOC %
void Process_SOC_355(const uint8_t *data) {
  int32_t soc = (uint16_t)(data[0] | (data[1] << 8));
  g_soc = soc > 100 ? 100 : soc;
  Stamp(g_soc_seen, g_soc_ms);
#if DEBUG_CAN
  Serial.printf("SOC: %ld\n", (long)g_soc);
#endif
}

// 0x802: bytes 0+1, uint16 little-endian, mV -> system voltage
void Process_SysVoltage_802(const uint8_t *data) {
  uint16_t raw = (uint16_t)(data[0] | (data[1] << 8));
  g_sys_voltage = raw / 1000.0f;
  Stamp(g_sysv_seen, g_sysv_ms);
#if DEBUG_CAN
  Serial.printf("Voltage: %.3f\n", raw / 1000.0f);
#endif
}

void Process_Sidelights(const uint8_t *data) {
  g_sidelights_on = (data[0] & LIGHTECU_SIDELIGHT_BIT) != 0;  // light ECU 0x310 byte 0 bit 0
  Stamp(g_side_seen, g_side_ms);
}

// Style button: light ECU 0x310 byte 0 bit 2 (IN3). See gs_style_input.h.
void Process_StyleButton(const uint8_t *data) {
  static gs_button_t button = {};
  if (gs_button_pressed(&button, data, millis())) g_style_presses++;
}

// Style number from the speedo, which is in charge of the style when present.
void Process_StyleFrame(const uint8_t *data) {
  uint8_t style = data[GS_STYLE_CAN_BYTE];
  if (style >= GS_STYLE_COUNT) return;
  g_style_frame = style;
  Stamp(g_style_seen, g_style_ms);
}

// Blocks on the TWAI driver queue: wakes only when a frame arrives.
#define CAN_QUIET_MS  100    // nothing received for this long: check we are still on the bus
#define CAN_REPORT_MS 5000

static volatile uint32_t g_loops;   // shows in the report whether loop() is running

void can_task(void *arg) {
  twai_message_t msg;
  uint32_t heard_ms = millis(), report_ms = heard_ms;
  while (1) {
    esp_err_t err = twai_receive(&msg, pdMS_TO_TICKS(CAN_QUIET_MS));
    uint32_t now = millis();
    if (now - report_ms >= CAN_REPORT_MS) {
      report_ms = now;
      CANBus_Report(g_loops, g_style_ms);
    }
    if (err == ESP_ERR_TIMEOUT) {
      CANBus_Recover(now - heard_ms);
      continue;
    }
    heard_ms = now;
    if (err != ESP_OK) {
      ESP_LOGE(TAG, "Message reception failed: %s", esp_err_to_name(err));
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    // 0x802 is too big for an 11-bit ID, so the ZombieVerter sends it as an extended frame
    if (msg.rtr || msg.extd != (msg.identifier > 0x7FF)) continue;
    if (gu_can_frame(&msg)) continue;   // firmware update

    switch (msg.identifier) {
      case 0x355:
        if (msg.data_length_code < 2) break;
        Process_SOC_355(msg.data);
        data_ready = true;
        break;
      case 0x802:
        if (msg.data_length_code < 2) break;
        Process_SysVoltage_802(msg.data);
        data_ready = true;
        break;
      case LIGHTECU_STATUS_ID:
        if (msg.data_length_code < 1) break;
        Process_Sidelights(msg.data);
        Process_StyleButton(msg.data);   // same frame (GS_STYLE_BTN_CAN_ID)
        data_ready = true;
        break;
      case GS_STYLE_CAN_ID:
        if (msg.data_length_code <= GS_STYLE_CAN_BYTE) break;
        Process_StyleFrame(msg.data);
        break;
      default:
        break;
    }
  }
}

// ---------------- Display updates (loop only) ----------------

void Update_SOC(void) {
  if (!Fresh(g_soc_seen, g_soc_ms, BMS_TIMEOUT_MS, millis())) {
    ui_set_soc(UI_NO_DATA);   // "--%"
    ui_set_soc_low(false);
    return;
  }
  int32_t soc = g_soc;
  ui_set_soc(soc);
  ui_set_soc_low(soc < SOC_LOW_PCT);
}

void Update_Backlight(void) {
  if (!g_fade_done) return;
  static int last_level = -1;
  int level = gu_installing() ? 0 : (Sidelights(millis()) ? BL_DIM : BL_NORMAL);
  if (level == last_level) return;
  last_level = level;
  Set_Backlight(level);
}

void Update_Values(void) {
  if (g_sweep_state == SWEEP_DONE) Update_SOC();  // don't override the startup sweep
  ui_set_voltage(Fresh(g_sysv_seen, g_sysv_ms, SYSV_TIMEOUT_MS, millis())
                 ? g_sys_voltage : UI_NO_VOLTAGE);
  Update_Backlight();
}

// ---------------- Display style (speedo style frame or IN3 button, saved in NVS) ----------------

static Preferences s_prefs;

static uint8_t Load_Style(void) {
  s_prefs.begin("ui", false);
  uint8_t s = s_prefs.getUChar("style", GS_STYLE_DEFAULT);
  return s < GS_STYLE_COUNT ? s : GS_STYLE_DEFAULT;
}

// Follow the speedo's style frame, or step on the IN3 button when there is no
// speedo on the bus (gs_style_resolve).
void Update_Style(uint32_t now) {
  static uint8_t handled = 0;
  uint8_t presses = g_style_presses;
  uint8_t steps   = (uint8_t)(presses - handled);   // wraps correctly
  handled = presses;
#if DEBUG_STYLE_CYCLE
  static uint32_t last_cycle = 0;
  steps = 0;
  if (now - last_cycle >= STYLE_CYCLE_MS) {
    last_cycle = now;
    steps = 1;
  }
  ui_set_style((uint8_t)((ui_get_style() + steps) % GS_STYLE_COUNT));
#else
  uint8_t next = gs_style_resolve(ui_get_style(), GS_STYLE_COUNT, steps,
                                  g_style_seen, g_style_frame, g_style_ms, now);
  if (next == ui_get_style()) return;
  ui_set_style(next);
  s_prefs.putUChar("style", next);   // only on a change, so flash wear stays low
#endif
}

void Tick_Fade(uint32_t now) {
  // Blank until the speedo starts its sweep (or GS_START_FALLBACK_MS), then ramp to BL_NORMAL.
  if (g_fade_done) return;
  if (!g_started) {
    if (!g_style_seen && now < GS_START_FALLBACK_MS) return;
    g_started  = true;
    g_start_ms = now;
  }
  uint32_t elapsed = now - g_start_ms;
  if (elapsed >= GS_START_FADE_MS) {
    g_fade_done = true;
    Update_Backlight();
  } else {
    Set_Backlight(elapsed * BL_NORMAL / GS_START_FADE_MS);
  }
}

void Run_Startup_Sweep(uint32_t now) {
  if (g_sweep_state == SWEEP_DONE) return;

  if (g_sweep_state == SWEEP_IDLE && g_started) {
    g_sweep_state    = SWEEP_UP;
    g_sweep_start_ms = now;
  }

  int32_t sweep_val = 0;
  uint32_t elapsed = now - g_sweep_start_ms;
  if (g_sweep_state == SWEEP_UP) {
    if (elapsed >= GS_SWEEP_UP_MS) {
      sweep_val = 100;
      g_sweep_state    = SWEEP_DOWN;
      g_sweep_start_ms = now;
    } else {
      sweep_val = (int32_t)(elapsed * 100 / GS_SWEEP_UP_MS);
    }
  } else if (g_sweep_state == SWEEP_DOWN) {
    if (elapsed >= GS_SWEEP_DOWN_MS) {
      // Sweep finished: show the live SOC straight away
      g_sweep_state = SWEEP_DONE;
      data_ready = false;
      Update_Values();
      return;
    }
    sweep_val = (int32_t)(100 - elapsed * 100 / GS_SWEEP_DOWN_MS);
  }

  ui_set_soc(sweep_val);
  ui_set_soc_low(sweep_val < SOC_LOW_PCT);
}

void setup(void) {
  Serial.begin(115200);
  Serial.println("begin");
  Drivers_Init();
  Set_Backlight(0);   // start dark, fade in via loop
  ui_init(Load_Style());   // shows --% and --.- until CAN data arrives

  Set_EXIO(EXIO_PIN4, Low);
  esp_reset_reason_t reason = esp_reset_reason();
  Serial.printf("Reset reason: %d\n", (int)reason);
  delay(500);
  CANBus_Init();
  gu_begin(FW_MARKER);

  xTaskCreatePinnedToCore(can_task, "CAN_Task", 4096, NULL, 2, NULL, 1);
}

void loop(void) {
  uint32_t now = millis();
  g_loops = g_loops + 1;

  Tick_Fade(now);
  Update_Style(now);
  Run_Startup_Sweep(now);

  static uint32_t last_refresh = 0;
  if (data_ready || (now - last_refresh) >= REFRESH_MS) {
    data_ready = false;       // the timer pass is what applies the timeouts
    last_refresh = now;
    Update_Values();
  }

  gu_loop(now);

  // Sleep until LVGL's next timer is due (1-5 ms)
  uint32_t wait_ms = lv_timer_handler();
  if (wait_ms > 5) wait_ms = 5;
  TickType_t ticks = pdMS_TO_TICKS(wait_ms);
  vTaskDelay(ticks ? ticks : 1);
}
