#include "EIDetector.h"
#include <Arduino.h>
#include <esp_camera.h>
#include <stackeye_inferencing.h>

#include "config.h"

static uint8_t s_rgb888[96 * 96 * 3];  // 27,648B: 内部RAMでOK
static QueueHandle_t s_queue = nullptr;
static EIDetector* s_self = nullptr;

// QVGA RGB565(ビッグエンディアン) → 中央240×240 → 96×96 RGB888(最近傍)
static bool capture_to_rgb888() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) return false;
  if (fb->format != PIXFORMAT_RGB565 || fb->len < 320 * 240 * 2) {
    esp_camera_fb_return(fb);
    return false;
  }
  const uint16_t* src = reinterpret_cast<const uint16_t*>(fb->buf);
  constexpr int kCrop = 240, kOffX = 40;
  uint8_t* dst = s_rgb888;
  for (int y = 0; y < 96; ++y) {
    const uint16_t* row = src + (y * kCrop / 96) * 320 + kOffX;
    for (int x = 0; x < 96; ++x) {
      uint16_t p = __builtin_bswap16(row[x * kCrop / 96]);  // ★スワップ必須
      *dst++ = (p >> 8) & 0xF8;
      *dst++ = (p >> 3) & 0xFC;
      *dst++ = (p << 3) & 0xF8;
    }
  }
  esp_camera_fb_return(fb);  // 推論前に返却(バッファ回転を止めない)
  return true;
}

// EI signal_t: 1ピクセル = float((r<<16)|(g<<8)|b)
static int ei_get_data(size_t offset, size_t length, float* out) {
  const uint8_t* p = s_rgb888 + offset * 3;
  for (size_t i = 0; i < length; ++i, p += 3) {
    out[i] = static_cast<float>((p[0] << 16) | (p[1] << 8) | p[2]);
  }
  return 0;
}

static void inference_task(void*) {
  for (;;) {
    if (!capture_to_rgb888()) { vTaskDelay(pdMS_TO_TICKS(10)); continue; }
    ei::signal_t sig;
    sig.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
    sig.get_data = &ei_get_data;
    ei_impulse_result_t result;
    if (run_classifier(&sig, &result, false) != EI_IMPULSE_OK) {
      vTaskDelay(pdMS_TO_TICKS(10));
      continue;
    }
    Detection det{};
    for (uint32_t i = 0; i < result.bounding_boxes_count; ++i) {
      const auto& bb = result.bounding_boxes[i];
      if (bb.value == 0) continue;  // FOMOの空エントリ
      if (bb.value > det.confidence) {
        det.found = true;
        det.labelId = 0;  // 単一ラベル(stickc)
        det.confidence = bb.value;
        det.cx = (bb.x + bb.width * 0.5f) / 96.0f;
        det.cy = (bb.y + bb.height * 0.5f) / 96.0f;
      }
    }
    det.timestampMs = millis();
    uint32_t inferMs = static_cast<uint32_t>(result.timing.dsp + result.timing.classification);
    if (s_self) s_self->setLastInferenceMs(inferMs);
    if (VERBOSE_DETECT_LOG) {
      Serial.printf("ei: t=%lu found=%d conf=%.2f cx=%.2f cy=%.2f dsp=%dms cls=%dms\n",
                    static_cast<unsigned long>(det.timestampMs), det.found, det.confidence,
                    det.cx, det.cy, result.timing.dsp, result.timing.classification);
    }
    xQueueOverwrite(s_queue, &det);
    // IDLE0に実行機会を渡す(これがないとタスクWDTが5秒でabortする。M2実測)
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}

bool EIDetector::begin() {
  s_self = this;
  s_queue = xQueueCreate(1, sizeof(Detection));
  if (!s_queue) return false;
  BaseType_t ok = xTaskCreatePinnedToCore(inference_task, "infer", 12288,
                                          nullptr, 2, nullptr, 0);  // Core0
  return ok == pdPASS;
}

bool EIDetector::poll(Detection& out) {
  if (!s_queue) return false;
  return xQueueReceive(s_queue, &out, 0) == pdTRUE;
}
