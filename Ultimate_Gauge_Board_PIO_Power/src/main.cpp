/* Power gauge - ESP32-S3 2.1" Ultimate Gauge Board                */
/* Based on the driver setup by Andy Valentine - Garage Tinkering  */
/*                                                                 */
/* Shows battery current (ISA shunt 0x521) and power (0x526).      */
/* Dark while charging (FOCCCI PortState in 0x357).                */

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
#define FW_MARKER "SEVFW:POWER:1.0.3"

// Set to 1 to cycle the display styles every STYLE_CYCLE_MS on the bench
// (no style button needed). The style is not saved while this is on.
#define DEBUG_STYLE_CYCLE 0
#define STYLE_CYCLE_MS    5000

// Set to 1 to print decoded CAN values to Serial (slows the CAN task)
#define DEBUG_CAN 0

// Backlight levels (see Set_Backlight for scaling)
#define BL_NORMAL  50
#define BL_DIM     25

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
#define SHUNT_TIMEOUT_MS       1000

// ---- Values written by the CAN task, read by loop() ----
volatile int32_t g_amps = 0;             // Battery current: -200A to 400A
volatile int32_t g_kw   = 0;             // Battery power:   -70kW to 300kW
volatile bool g_sidelights_on = false;   // light ECU 0x310
volatile bool g_charge_mode   = false;   // FOCCCI 0x357: screen off while charging
volatile bool data_ready      = false;   // New incoming data
volatile uint8_t  g_style_presses = 0;      // style button presses (light ECU IN3), counted by the CAN task
volatile uint8_t  g_style_frame   = 0;      // style number from the speedo (GS_STYLE_CAN_ID)
volatile uint32_t g_style_ms      = 0;      // when it arrived
volatile bool     g_style_seen    = false;

// Arrival time of each value, for the timeouts
volatile uint32_t g_amps_ms = 0, g_kw_ms = 0, g_side_ms = 0, g_chg_ms = 0;
volatile bool     g_amps_seen = false, g_kw_seen = false, g_side_seen = false, g_chg_seen = false;

// ---- loop()-only state ----
bool     g_started   = false;   // the backlight fade and sweep have begun
uint32_t g_start_ms  = 0;
bool     g_fade_done = false;

enum AnimState { ANIM_IDLE, ANIM_SWEEP_UP, ANIM_SWEEP_DOWN, ANIM_DONE };
AnimState g_anim_state    = ANIM_IDLE;
uint32_t  g_anim_start_ms = 0;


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

static bool Charging(uint32_t now) {
  return g_charge_mode && Fresh(g_chg_seen, g_chg_ms, CHARGE_TIMEOUT_MS, now);
}

// No shunt data reads as 0, not as the last value
static int32_t Amps(uint32_t now) { return Fresh(g_amps_seen, g_amps_ms, SHUNT_TIMEOUT_MS, now) ? g_amps : 0; }
static int32_t KW(uint32_t now)   { return Fresh(g_kw_seen,   g_kw_ms,   SHUNT_TIMEOUT_MS, now) ? g_kw   : 0; }

// ---------------- CAN decoding (runs in the CAN task) ----------------

static int32_t read_le_i32(const uint8_t *b) {
  return (int32_t)((uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24));
}

void Process_Amps(const uint8_t *bytes) {
  // ISA shunt 0x521: amps (mA), bytes 2-5 little-endian
  int32_t raw = read_le_i32(&bytes[2]);
  g_amps = -(raw / 1000);
  Stamp(g_amps_seen, g_amps_ms);
#if DEBUG_CAN
  Serial.printf("Amps raw mA: %ld  Amps: %ld\n", (long)raw, (long)g_amps);
#endif
}

void Process_KW(const uint8_t *bytes) {
  // ISA shunt 0x526: power (W), bytes 2-5 little-endian
  int32_t raw = read_le_i32(&bytes[2]);
  g_kw = -(raw / 1000);
  Stamp(g_kw_seen, g_kw_ms);
#if DEBUG_CAN
  Serial.printf("kW raw W: %ld  kW: %ld\n", (long)raw, (long)g_kw);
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

void Process_ChargeMode(const uint8_t *data) {
  uint8_t ps = data[FOCCCI_PORTSTATE_BYTE];   // FOCCCI PortState
  g_charge_mode = (ps == 3 || ps == 4);       // ChargingAC / ChargingDC
  Stamp(g_chg_seen, g_chg_ms);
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
    if (msg.extd || msg.rtr) continue;
    if (gu_can_frame(&msg)) continue;   // firmware update

    switch (msg.identifier) {
      case 0x521:
        if (msg.data_length_code < 6) break;
        Process_Amps(msg.data);
        data_ready = true;
        break;
      case 0x526:
        if (msg.data_length_code < 6) break;
        Process_KW(msg.data);
        data_ready = true;
        break;
      case LIGHTECU_STATUS_ID:
        if (msg.data_length_code < 1) break;
        Process_Sidelights(msg.data);
        Process_StyleButton(msg.data);   // same frame (GS_STYLE_BTN_CAN_ID)
        data_ready = true;
        break;
      case FOCCCI_PORT_ID:
        if (msg.data_length_code <= FOCCCI_PORTSTATE_BYTE) break;
        Process_ChargeMode(msg.data);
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

void Update_Backlight(void) {
  if (!g_fade_done) return;
  static int last_level = -1;
  int level = (Charging(millis()) || gu_installing()) ? 0 : (Sidelights(millis()) ? BL_DIM : BL_NORMAL);
  if (level == last_level) return;
  last_level = level;
  Set_Backlight(level);
}

void Update_Values(void) {
  uint32_t now = millis();
  ui_set_amps(Amps(now));
  ui_set_kw(KW(now));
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
  // Screen stays off if charge mode is active.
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
  } else if (!Charging(now)) {
    Set_Backlight(elapsed * BL_NORMAL / GS_START_FADE_MS);
  }
}

void Tick_Animation(uint32_t now) {
  if (g_anim_state == ANIM_IDLE) {
    if (!g_started) return;
    g_anim_state    = ANIM_SWEEP_UP;
    g_anim_start_ms = now;
  }

  uint32_t elapsed = now - g_anim_start_ms;

  if (g_anim_state == ANIM_SWEEP_UP) {
    float t = (float)elapsed / GS_SWEEP_UP_MS;
    if (t > 1.0f) t = 1.0f;
    ui_set_amps(UI_AMPS_MIN + (int32_t)(t * (UI_AMPS_MAX - UI_AMPS_MIN)));
    ui_set_kw  (UI_KW_MIN   + (int32_t)(t * (UI_KW_MAX   - UI_KW_MIN)));
    if (elapsed >= GS_SWEEP_UP_MS) {
      g_anim_state    = ANIM_SWEEP_DOWN;
      g_anim_start_ms = now;
    }
    return;
  }

  if (g_anim_state == ANIM_SWEEP_DOWN) {
    // Sweep from peak down to the current CAN value
    float t = (float)elapsed / GS_SWEEP_DOWN_MS;
    if (t > 1.0f) t = 1.0f;
    ui_set_amps(UI_AMPS_MAX + (int32_t)(t * (Amps(now) - UI_AMPS_MAX)));
    ui_set_kw  (UI_KW_MAX   + (int32_t)(t * (KW(now)   - UI_KW_MAX)));
    if (elapsed >= GS_SWEEP_DOWN_MS) {
      g_anim_state = ANIM_DONE;
      data_ready = false;
      Update_Values();
    }
  }
}

void setup(void) {
  Serial.begin(115200);
  Serial.println("begin");
  Drivers_Init();
  Set_Backlight(0);   // start dark, fade in via loop
  ui_init(Load_Style());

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

  static uint32_t last_refresh = 0;
  if (g_anim_state != ANIM_DONE) {
    Tick_Animation(now);
  } else if (data_ready || (now - last_refresh) >= REFRESH_MS) {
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
