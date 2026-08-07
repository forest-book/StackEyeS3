#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <img_converters.h>
#include "config.h"
#include "camera/Camera.h"

static uint32_t s_frames = 0;
static uint32_t s_lastReport = 0;
static bool s_sdOk = false;
static uint16_t* s_cropBuf = nullptr;
static uint32_t s_saveSeq = 0;

// 中央240x240クロップ→JPEG→SD保存(収集ファームの先行検証)
// SD書込中はLCD描画を行わない(同一SPIバス共有のため)
static void saveJpegToSd() {
  if (!s_sdOk || !s_cropBuf) {
    Serial.println("save: SD not ready");
    return;
  }
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("save: no frame");
    return;
  }
  const uint16_t* src = reinterpret_cast<const uint16_t*>(fb->buf);
  for (int y = 0; y < 240; ++y) {
    memcpy(s_cropBuf + y * 240, src + y * 320 + 40, 240 * sizeof(uint16_t));
  }
  esp_camera_fb_return(fb);

  uint8_t* jpg = nullptr;
  size_t jpgLen = 0;
  if (!fmt2jpg(reinterpret_cast<uint8_t*>(s_cropBuf), 240 * 240 * 2,
               240, 240, PIXFORMAT_RGB565, 80, &jpg, &jpgLen)) {
    Serial.println("save: fmt2jpg failed");
    return;
  }

  char path[32];
  do {
    snprintf(path, sizeof(path), "/m0test_%03lu.jpg",
             static_cast<unsigned long>(s_saveSeq++));
  } while (SD.exists(path));

  bool ok = false;
  File f = SD.open(path, FILE_WRITE);
  if (f) {
    ok = (f.write(jpg, jpgLen) == jpgLen);
    f.close();
  }
  free(jpg);
  Serial.printf("save: %s %s (%u bytes)\n", path, ok ? "ok" : "WRITE FAILED",
                static_cast<unsigned>(jpgLen));

  M5.Display.fillRect(0, 0, 320, 24, ok ? TFT_DARKGREEN : TFT_RED);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.setCursor(4, 4);
  M5.Display.printf("%s %s", ok ? "saved" : "FAILED", path);
  delay(600);  // 保存結果を視認できるよう一瞬表示(その間プレビュー停止)
}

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

  SPI.begin(36, 35, 37, 4);  // SCK, MISO, MOSI, SS(CoreS3のTFカードピン)
  s_sdOk = SD.begin(4, SPI, 25000000);
  Serial.printf("SD mount: %s\n", s_sdOk ? "ok" : "FAILED");
  if (s_sdOk) {
    s_cropBuf = static_cast<uint16_t*>(
        heap_caps_malloc(240 * 240 * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
    if (!s_cropBuf) {
      Serial.println("crop buffer alloc FAILED");
      s_sdOk = false;
    }
  }

  Serial.println("StackEye M0: camera ok, preview start (bottom-btn=save)");
}

void loop() {
  M5.update();

  // 下部タッチ帯(仮想BtnA/B/C)。実機で反応しない場合があるため右上SAVEボタンが主
  if (M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed()) {
    Serial.println("virtual button pressed");
    saveJpegToSd();
  }

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    Serial.printf("touch: x=%d y=%d\n", t.x, t.y);  // 全タッチを記録(タッチ帯の診断も兼ねる)
    if (t.x >= 245 && t.y <= 35) {
      saveJpegToSd();  // 画面右上のSAVEボタン
    } else if (t.y < 240) {
      M5.Speaker.tone(FOUND_TONE1_HZ, FOUND_TONE1_MS);
      delay(FOUND_TONE1_MS);
      M5.Speaker.tone(FOUND_TONE2_HZ, FOUND_TONE2_MS);
    }
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (fb) {
    M5.Display.pushImage(0, 0, 320, 240, reinterpret_cast<uint16_t*>(fb->buf));
    esp_camera_fb_return(fb);
    // プレビューの上にSAVEボタンを毎フレーム重ね描き
    M5.Display.fillRect(245, 0, 75, 30, TFT_ORANGE);
    M5.Display.setTextColor(TFT_BLACK);
    M5.Display.setCursor(254, 7);
    M5.Display.print("SAVE");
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
