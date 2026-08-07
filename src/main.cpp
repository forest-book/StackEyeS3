#include <M5Unified.h>
#include "config.h"
#include "camera/Camera.h"

static uint32_t s_frames = 0;
static uint32_t s_lastReport = 0;

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;  // 0のままだとM5UnifiedはSerial.beginを呼ばない(USB CDC無効のまま)
  M5.begin(cfg);
  M5.Speaker.setVolume(255);
  M5.Display.setTextSize(2);

  Serial.println("StackEye M0: boot, camera init...");
  if (!CameraInit()) {
    M5.Display.println("CAMERA INIT FAILED");
    Serial.println("StackEye M0: camera init FAILED");
    for (;;) { M5.update(); delay(100); }
  }
  M5.Display.setSwapBytes(true);  // esp32-cameraのRGB565はビッグエンディアン
  Serial.println("StackEye M0: camera ok, preview start");
}

void loop() {
  M5.update();

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    Serial.printf("touch: x=%d y=%d\n", t.x, t.y);
    M5.Speaker.tone(FOUND_TONE1_HZ, FOUND_TONE1_MS);
    delay(FOUND_TONE1_MS);
    M5.Speaker.tone(FOUND_TONE2_HZ, FOUND_TONE2_MS);
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (fb) {
    M5.Display.pushImage(0, 0, 320, 240, reinterpret_cast<uint16_t*>(fb->buf));
    esp_camera_fb_return(fb);
    ++s_frames;
  }

  uint32_t now = millis();
  if (now - s_lastReport >= 1000) {
    Serial.printf("fps=%lu heap=%u psram=%u\n",
                  static_cast<unsigned long>(s_frames),
                  ESP.getFreeHeap(), ESP.getFreePsram());
    s_frames = 0;
    s_lastReport = now;
  }
}
