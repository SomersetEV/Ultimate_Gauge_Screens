// Drive simulator for the gauge screens, on a LILYGO T-CAN485.
// Loops a real ZombieVerter drive (src/drive_data.h) in the frames the screens and the
// speedo read. Listens for 3 s first, and leaves out any frame something else already sends.
//
// Serial, 115200 baud:  p = pause / resume   r = back to the start   s = road speed on / off
//
// ROAD SPEED IS OFF AT EVERY START: the speedo adds it to the odometer it saves.
#include <Arduino.h>
#include "driver/twai.h"
#include "drive_data.h"

#define CAN_TX  GPIO_NUM_27
#define CAN_RX  GPIO_NUM_26
#define CAN_SE  23            // transceiver: low = normal speed
#define V5_EN   16            // supply for the transceiver
#define LISTEN_MS 3000

// Not in the log, so assumed:
#define RPM_PER_KPH   55.0f   // 5275 rpm = 60 mph, which fits how fast the log accelerates
#define CELLS         96      // cells in series, to turn pack volts into cell volts
#define CELL_SPREAD   15      // mV between the lowest and highest cell
#define BATTERY_C     15
#define SYSTEM_MV     13800

enum { AMPS, WATTS, SOC, CELLV, TEMPS, SYSTEM, GEAR, SPEED, RPM, FRAMES };
static struct { uint32_t id; uint8_t len; uint8_t every; const char *name; bool taken; } F[FRAMES] = {
  { 0x521, 6, 1,  "current" },       // every: drive steps (50 ms) between frames
  { 0x526, 6, 1,  "power" },
  { 0x355, 8, 10, "SOC" },
  { 0x373, 8, 10, "cells" },
  { 0x126, 8, 2,  "temps" },
  { 0x802, 8, 2,  "12V/heater" },    // over 0x7FF, so an extended frame, as the ZombieVerter sends it
  { 0x7F0, 8, 2,  "gear" },
  { 0x7F1, 8, 2,  "road speed" },
  { 0x7F2, 8, 1,  "rpm" },
};

static bool     s_speed = false, s_paused = false;
static uint32_t s_pos, s_tick, s_sent, s_failed;
static const uint32_t N = sizeof(DRIVE) / sizeof(DRIVE[0]);

// Heater watts, made up (the log has none). An 80 s cycle: off, warming up to 5 kW, easing
// back to 1.2 kW, off again, so the Temps screen's heater row comes and goes.
static int heater_w() {
  int t = s_pos * DRIVE_STEP_MS % 80000;
  int ripple = (int)(s_pos / 10 * 37 % 81) - 40;
  if (t < 10000 || t >= 70000) return 0;
  if (t < 20000) return (t - 10000) / 2;
  if (t < 45000) return 5000 + ripple;
  if (t < 60000) return 5000 - (t - 45000) * 38 / 150;
  return 1200 + ripple;
}

static void le16(uint8_t *b, int v) { b[0] = v; b[1] = v >> 8; }
static void le32(uint8_t *b, int32_t v) { le16(b, v); le16(b + 2, v >> 16); }

static void send(int f, const Sample &s) {
  if (F[f].taken || (f == SPEED && !s_speed)) return;
  static uint8_t count;
  twai_message_t m = {};
  m.identifier = F[f].id;
  m.extd = F[f].id > 0x7FF;
  m.data_length_code = F[f].len;
  uint8_t *d = m.data;
  int cell = (int)s.decivolts * 100 / CELLS;   // mV
  switch (f) {
    // ISA shunt: channel, counter, then the value. Negative = out of the battery.
    case AMPS:   d[0] = 0; d[1] = count++ & 15; le32(d + 2, (int32_t)s.deciamps * 100); break;
    case WATTS:  d[0] = 5; d[1] = count & 15;   le32(d + 2, (int32_t)s.deciamps * s.decivolts / 100); break;
    case SOC:    le16(d, s.soc); le16(d + 2, 100); break;
    case CELLV:  le16(d, cell - CELL_SPREAD / 2); le16(d + 2, cell + CELL_SPREAD / 2);
                 le16(d + 4, 273 + BATTERY_C); le16(d + 6, 274 + BATTERY_C); break;
    case TEMPS:  le16(d + 4, s.inv_c); le16(d + 6, s.motor_c); break;
    case SYSTEM: le16(d, SYSTEM_MV); le16(d + 2, heater_w()); break;
    case GEAR:   d[0] = s.gear; break;
    case SPEED:  le16(d, (int)(abs(s.rpm) / RPM_PER_KPH + 0.5f)); break;
    case RPM:    le16(d, s.rpm); break;
  }
  if (twai_transmit(&m, 0) == ESP_OK) s_sent++; else s_failed++;
}

// Reads what others send. Our own frames don't come back, so one of ours arriving means
// something real sends it: leave that one alone.
static void receive(bool list) {
  static uint32_t seen[40]; static int n;
  twai_message_t m;
  while (twai_receive(&m, 0) == ESP_OK) {
    for (auto &f : F) if (m.identifier == f.id && !f.taken) {
      f.taken = true;
      Serial.printf("0x%03lX (%s) comes from another device: not sending it\n", (unsigned long)f.id, f.name);
    }
    bool known = false;
    for (int i = 0; i < n; i++) known |= seen[i] == m.identifier;
    if (!known && n < 40) {
      seen[n++] = m.identifier;
      Serial.printf("heard 0x%03lX\n", (unsigned long)m.identifier);
    }
  }
}

static void start(twai_mode_t mode) {
  twai_general_config_t g = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX, CAN_RX, mode);
  g.tx_queue_len = 32; g.rx_queue_len = 64;
  twai_timing_config_t t = TWAI_TIMING_CONFIG_500KBITS();
  twai_filter_config_t f = TWAI_FILTER_CONFIG_ACCEPT_ALL();
  ESP_ERROR_CHECK(twai_driver_install(&g, &t, &f));
  ESP_ERROR_CHECK(twai_start());
}

void setup() {
  Serial.begin(115200);
  pinMode(V5_EN, OUTPUT); digitalWrite(V5_EN, HIGH);
  pinMode(CAN_SE, OUTPUT); digitalWrite(CAN_SE, LOW);
  Serial.printf("\nDrive simulator, %lu s loop. Listening first.\n", (unsigned long)(N * DRIVE_STEP_MS / 1000));
  start(TWAI_MODE_LISTEN_ONLY);
  for (uint32_t t = millis(); millis() - t < LISTEN_MS; delay(5)) receive(true);
  twai_stop(); twai_driver_uninstall();
  start(TWAI_MODE_NORMAL);
  Serial.println("Driving. Road speed is OFF (it would add miles to the speedo's odometer): s turns it on.");
}

void loop() {
  static TickType_t wake = xTaskGetTickCount();
  vTaskDelayUntil(&wake, pdMS_TO_TICKS(DRIVE_STEP_MS));
  receive(false);

  while (Serial.available()) switch (Serial.read()) {
    case 'p': s_paused = !s_paused; Serial.println(s_paused ? "paused: frames stop" : "resumed"); break;
    case 'r': s_pos = 0; Serial.println("back to the start"); break;
    case 's': s_speed = !s_speed; Serial.println(s_speed ? "road speed ON: the odometer will count" : "road speed OFF"); break;
  }

  twai_status_info_t st;
  twai_get_status_info(&st);
  if (st.state == TWAI_STATE_BUS_OFF) twai_initiate_recovery();
  else if (st.state == TWAI_STATE_STOPPED) twai_start();

  const Sample &s = DRIVE[s_pos];
  if (!s_paused) {
    if (st.state == TWAI_STATE_RUNNING)
      for (int f = 0; f < FRAMES; f++) if ((s_tick + f) % F[f].every == 0) send(f, s);
    s_pos = (s_pos + 1) % N;
  }
  if (s_tick++ % (1000 / DRIVE_STEP_MS) == 0)
    Serial.printf("%3lu s  %5d rpm  %6.1f A  %5.1f V  motor %d C  inv %d C  SOC %d%%  %c  heater %d W | sent %lu failed %lu, state %d, "
                  "tx err %lu, bus err %lu\n",
                  (unsigned long)(s_pos * DRIVE_STEP_MS / 1000), s.rpm, s.deciamps / 10.0, s.decivolts / 10.0, s.motor_c, s.inv_c,
                  s.soc, s.gear < 0 ? 'R' : 'D', heater_w(), (unsigned long)s_sent, (unsigned long)(s_failed + st.tx_failed_count),
                  (int)st.state, (unsigned long)st.tx_error_counter, (unsigned long)st.bus_error_count);
}
