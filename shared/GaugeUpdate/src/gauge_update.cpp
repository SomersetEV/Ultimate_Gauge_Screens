#include "gauge_update.h"

#include <Arduino.h>
#include <string.h>
#include <esp_heap_caps.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <mbedtls/sha256.h>
#include <miniz.h>   // zlib decompression in the chip's ROM

#include "gu_overlay.h"
#include "gu_protocol.h"
#include "gu_receiver.h"

static const char *TAG = "UPDATE";

#define ALIVE_ID         0x7F3    // the speedo's style frame, once a second
#define TRIAL_RUN_MS     10000    // past the fade-in and the startup sweep
#define BLACKOUT_MS      400      // time for loop() to turn the backlight off
#define FLASH_CHUNK      16384

static gu_rx_t           s_rx;
static SemaphoreHandle_t s_lock;         // guards s_rx
static volatile bool     s_speedo_heard;
static volatile bool     s_installing;
static bool              s_on_trial;

// Arduino would otherwise accept new firmware before setup() has even run.
extern "C" bool verifyRollbackLater() { return true; }

// ---------------- Receiver hooks ----------------

static void *psram_alloc(size_t size) { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }

static void can_send(uint16_t id, const uint8_t *data, uint8_t len) {
  twai_message_t msg = {};
  msg.identifier       = id;
  msg.data_length_code = len;
  memcpy(msg.data, data, len);
  twai_transmit(&msg, 0);   // a lost reply is asked for again
}

static const gu_rx_ops_t OPS = { psram_alloc, heap_caps_free, can_send };

// ---------------- Checking (loop, no lock: see gu_receiver.h) ----------------

static uint8_t *s_firmware;       // decompressed, waiting for APPLY
static uint32_t s_firmware_size;

static void drop_firmware(void) {
  heap_caps_free(s_firmware);
  s_firmware = NULL;
}

static bool hash_matches(const uint8_t *data, size_t size, const uint8_t *want) {
  uint8_t hash[32];
  return mbedtls_sha256(data, size, hash, 0) == 0 && memcmp(hash, want, sizeof(hash)) == 0;
}

static uint8_t unpack(const uint8_t *stream, uint32_t size, uint32_t max_size) {
  gu_header_t h;
  if (!gu_header_parse(stream, &h) || h.target != s_rx.target) return GU_ERR_WRONG_IMAGE;
  if (h.comp_size != size - GU_HEADER_SIZE || h.raw_size > max_size) return GU_ERR_SIZE;
  const uint8_t *packed = stream + GU_HEADER_SIZE;
  if (!hash_matches(packed, h.comp_size, h.comp_sha256)) return GU_ERR_HASH;

  drop_firmware();
  s_firmware = (uint8_t *)psram_alloc(h.raw_size);
  tinfl_decompressor *inflator = (tinfl_decompressor *)malloc(sizeof(tinfl_decompressor));
  if (!s_firmware || !inflator) {
    free(inflator);
    drop_firmware();
    return GU_ERR_NO_MEMORY;
  }
  size_t in = h.comp_size, out = h.raw_size;
  tinfl_init(inflator);
  tinfl_status status = tinfl_decompress(inflator, packed, &in, s_firmware, s_firmware, &out,
                                         TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  free(inflator);

  uint8_t error = GU_OK;
  if (status != TINFL_STATUS_DONE || out != h.raw_size || !hash_matches(s_firmware, h.raw_size, h.raw_sha256)) {
    error = GU_ERR_HASH;
  } else if (!gu_marker_in_image(s_firmware, h.raw_size, s_rx.target)) {
    error = GU_ERR_WRONG_IMAGE;
  }
  if (error) drop_firmware();
  s_firmware_size = h.raw_size;
  return error;
}

// ---------------- Installing (loop) ----------------

static bool write_firmware(void) {
  const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
  if (!slot || !s_firmware) return false;

  esp_ota_handle_t ota;
  esp_err_t err = esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "begin: %s", esp_err_to_name(err));
    return false;
  }
  for (uint32_t at = 0; at < s_firmware_size && err == ESP_OK; at += FLASH_CHUNK) {
    uint32_t n = s_firmware_size - at;
    err = esp_ota_write(ota, s_firmware + at, n < FLASH_CHUNK ? n : FLASH_CHUNK);
    vTaskDelay(1);
  }
  if (err == ESP_OK) err = esp_ota_end(ota);   // reads the image back and checks it
  else               esp_ota_abort(ota);
  if (err == ESP_OK) err = esp_ota_set_boot_partition(slot);
  if (err != ESP_OK) ESP_LOGE(TAG, "install: %s", esp_err_to_name(err));
  return err == ESP_OK;
}

// ---------------- Trial of new firmware ----------------

static void trial_begin(void) {
  esp_ota_img_states_t state;
  s_on_trial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
               state == ESP_OTA_IMG_PENDING_VERIFY;
  s_rx.unconfirmed = s_on_trial;
  // Set until the failed copy is overwritten by the next update
  if (esp_ota_get_last_invalid_partition()) s_rx.error = GU_ERR_ROLLED_BACK;
}

static void trial_tick(uint32_t now) {
  if (!s_on_trial) return;
  if (now >= TRIAL_RUN_MS && s_speedo_heard) {
    if (esp_ota_mark_app_valid_cancel_rollback() != ESP_OK) return;   // try again next time
    ESP_LOGI(TAG, "new firmware accepted");
    s_on_trial = false;
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_rx.unconfirmed = false;
    xSemaphoreGive(s_lock);
  } else if (now >= GU_TRIAL_MS) {
    ESP_LOGE(TAG, "speedo not heard on CAN: going back to the old firmware");
    esp_ota_mark_app_invalid_rollback_and_reboot();
    s_on_trial = false;   // only reached if there is nothing to go back to
  }
}

// ---------------- Interface ----------------

void gu_begin(const char *marker) {
  uint8_t      target;
  gu_version_t version;
  if (!gu_marker_parse(marker, &target, &version)) {
    ESP_LOGE(TAG, "bad marker \"%s\": updates are off", marker);
    return;
  }
  const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
  gu_rx_init(&s_rx, &OPS, target, version, slot ? slot->size : 0);
  trial_begin();
  Serial.printf("Firmware %s%s\n", marker, s_on_trial ? " (on trial)" : "");
  s_lock = xSemaphoreCreateMutex();   // last: the calls below do nothing without it
}

bool gu_can_frame(const twai_message_t *msg) {
  if (!s_lock) return false;
  if (msg->identifier == ALIVE_ID) s_speedo_heard = true;
  if (msg->identifier != GU_ID_COMMAND && msg->identifier != GU_ID_DATA) return false;
  uint8_t len = msg->data_length_code > 8 ? 8 : msg->data_length_code;
  xSemaphoreTake(s_lock, portMAX_DELAY);
  gu_rx_frame(&s_rx, (uint16_t)msg->identifier, msg->data, len, millis());
  xSemaphoreGive(s_lock);
  return true;
}

bool gu_installing(void) { return s_installing; }

void gu_loop(uint32_t now) {
  if (!s_lock) return;
  trial_tick(now);

  xSemaphoreTake(s_lock, portMAX_DELAY);
  gu_rx_tick(&s_rx, millis());      // not `now`: a frame may have come in since
  uint8_t  state   = s_rx.state;
  int      percent = gu_rx_percent(&s_rx);
  uint8_t *stream  = s_rx.buffer;
  uint32_t size    = s_rx.size;
  uint32_t max     = s_rx.max_size;
  xSemaphoreGive(s_lock);

  static uint32_t blackout_ms;
  switch (state) {
    case GU_STATE_RECEIVING:
      gu_overlay_show("Updating", percent);
      break;

    case GU_STATE_CHECKING: {
      gu_overlay_show("Checking", -1);
      gu_overlay_draw_now();        // the next step takes a second or two
      uint8_t error = unpack(stream, size, max);
      if (error) ESP_LOGE(TAG, "image refused: %u", error);
      xSemaphoreTake(s_lock, portMAX_DELAY);
      gu_rx_checked(&s_rx, error, millis());
      xSemaphoreGive(s_lock);
      break;
    }

    case GU_STATE_READY:
      gu_overlay_show("Ready", -1);
      break;

    case GU_STATE_INSTALLING: {
      if (!s_installing) {
        s_installing = true;
        blackout_ms  = now;
        break;
      }
      if (now - blackout_ms < BLACKOUT_MS) break;
      if (write_firmware()) esp_restart();
      drop_firmware();
      xSemaphoreTake(s_lock, portMAX_DELAY);
      gu_rx_install_failed(&s_rx, GU_ERR_FLASH);
      xSemaphoreGive(s_lock);
      s_installing = false;
      break;
    }

    default:
      if (s_firmware) drop_firmware();   // READY was abandoned
      gu_overlay_hide();
      break;
  }
}
