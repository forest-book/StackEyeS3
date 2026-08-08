// データ収集ファーム(env:cores3-collect)
// Edge Impulse学習用の画像をCoreS3自身のカメラで撮って集めるための専用ファーム。
// カメラ→中央240x240クロップ→fmt2jpg→SD保存の本体シーケンスは
// M0で実機検証済みのコード(git 4304fe4 の src/main.cpp)をそのまま流用し、
// 収集作業に必要なUX(連番管理・カウンタ・ガイド枠)を追加している。
// 本体ファーム(src/main.cpp、M1統合済み)には一切依存しない。
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <img_converters.h>
#include "config.h"
#include "camera/Camera.h"

// 保存されるのは中央240x240(= 列40..279)。ガイド枠はこの境界に描く。
static constexpr int16_t kCropX0 = 40;
static constexpr int16_t kCropX1 = 280;  // 排他的境界(crop幅240)
static constexpr int16_t kGuideThickness = 2;
static constexpr int16_t kFailToneHz = 400;
static constexpr int16_t kFailToneMs = 200;

static uint32_t s_frames = 0;
static uint32_t s_lastReport = 0;
static bool s_sdOk = false;
static uint16_t* s_cropBuf = nullptr;
static uint32_t s_nextSeq = 1;  // 次に使う連番(起動時スキャンで決定)

static void buildPath(char* out, size_t outLen, uint32_t seq) {
  snprintf(out, outLen, "/collect/img_%04u.jpg", static_cast<unsigned>(seq));
}

// 起動時に既存ファイルをスキャンして次の空き番号を探す(do-while SD.exists方式)。
static uint32_t scanStartSeq() {
  uint32_t seq = 1;
  char path[40];
  do {
    buildPath(path, sizeof(path), seq);
    if (!SD.exists(path)) break;
    ++seq;
  } while (true);
  return seq;
}

static void showBanner(bool ok, const char* text) {
  M5.Display.fillRect(0, 0, 320, 24, ok ? TFT_DARKGREEN : TFT_RED);
  M5.Display.setTextColor(TFT_WHITE);
  M5.Display.setTextSize(2);
  M5.Display.setCursor(4, 4);
  M5.Display.print(text);
  delay(600);
}

static void playOkTone() { M5.Speaker.tone(SELECT_TONE_HZ, SELECT_TONE_MS); }
static void playFailTone() { M5.Speaker.tone(kFailToneHz, kFailToneMs); }

// SAVEボタン押下時のみ呼ばれる。SD書込が終わるまでLCD描画は一切行わない
// (書込中の描画禁止制約)。結果バナー/音は書込・close・freeが完了した後だけ。
static void saveJpegToSd() {
  if (!s_sdOk || !s_cropBuf) {
    Serial.println("save: SD not ready");
    playFailTone();
    return;
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("save: no frame");
    playFailTone();
    showBanner(false, "no frame");
    return;
  }
  const uint16_t* src = reinterpret_cast<const uint16_t*>(fb->buf);
  for (int y = 0; y < 240; ++y) {
    memcpy(s_cropBuf + y * 240, src + y * 320 + kCropX0, 240 * sizeof(uint16_t));
  }
  esp_camera_fb_return(fb);

  uint8_t* jpg = nullptr;
  size_t jpgLen = 0;
  if (!fmt2jpg(reinterpret_cast<uint8_t*>(s_cropBuf), 240 * 240 * 2, 240, 240,
               PIXFORMAT_RGB565, 80, &jpg, &jpgLen)) {
    Serial.println("save: fmt2jpg failed");
    playFailTone();
    showBanner(false, "encode fail");
    return;
  }

  char path[40];
  buildPath(path, sizeof(path), s_nextSeq);

  bool ok = false;
  File f = SD.open(path, FILE_WRITE);
  if (f) {
    ok = (f.write(jpg, jpgLen) == jpgLen);
    f.close();
  }

  if (ok) {
    Serial.printf("save: %s ok (%u bytes)\n", path, static_cast<unsigned>(jpgLen));
  } else {
    Serial.printf("save: %s WRITE FAILED\n", path);
  }

  // ここまででSD書込(open/write/close)は完了済み。以降はLCD描画のみ。
  char banner[64];
  if (ok) {
    snprintf(banner, sizeof(banner), "%s %.1fKB", path, jpgLen / 1024.0f);
  } else {
    snprintf(banner, sizeof(banner), "FAILED %s", path);
  }
  showBanner(ok, banner);
  ok ? playOkTone() : playFailTone();

  if (ok) ++s_nextSeq;
  free(jpg);
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  M5.Speaker.setVolume(255);
  M5.Display.setTextSize(2);

  Serial.println("collect: boot, camera init...");
  if (!CameraInit()) {
    M5.Display.setTextColor(TFT_RED);
    M5.Display.setCursor(4, 4);
    M5.Display.println("CAMERA INIT FAILED");
    for (;;) {
      M5.update();
      delay(100);
    }
  }
  M5.Display.setSwapBytes(true);

  SPI.begin(36, 35, 37, 4);
  s_sdOk = SD.begin(4, SPI, 25000000);
  Serial.printf("SD mount: %s\n", s_sdOk ? "ok" : "FAILED");

  if (s_sdOk) {
    s_cropBuf = static_cast<uint16_t*>(
        heap_caps_malloc(240 * 240 * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
    if (!s_cropBuf) {
      Serial.println("collect: crop buffer alloc failed");
      s_sdOk = false;
    }
  }

  if (s_sdOk) {
    if (!SD.exists("/collect")) SD.mkdir("/collect");
    s_nextSeq = scanStartSeq();
    Serial.printf("collect: start seq=%04u (%u already saved)\n",
                  static_cast<unsigned>(s_nextSeq),
                  static_cast<unsigned>(s_nextSeq - 1));
  } else {
    Serial.println("collect: SD not available, save disabled");
  }
}

void loop() {
  M5.update();

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    // 右上SAVEボタン(流用元と同じ座標)のみが保存トリガー。タッチ自体の音は無し。
    if (t.x >= 245 && t.y <= 35) saveJpegToSd();
  }

  camera_fb_t* fb = esp_camera_fb_get();
  if (fb) {
    M5.Display.pushImage(0, 0, 320, 240, reinterpret_cast<uint16_t*>(fb->buf));
    esp_camera_fb_return(fb);

    // クロップガイド枠: 保存される中央240x240(列40..279)の境界を常時表示。
    // 枠の外側は保存されないことが撮影者に一目でわかるようにする。
    M5.Display.fillRect(kCropX0, 0, kGuideThickness, 240, TFT_GREEN);
    M5.Display.fillRect(kCropX1 - kGuideThickness, 0, kGuideThickness, 240, TFT_GREEN);

    // 左上: 通算保存枚数(今セッションではなく連番-1)
    M5.Display.setTextSize(1);
    M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Display.setCursor(2, 2);
    M5.Display.printf("%u saved", static_cast<unsigned>(s_nextSeq - 1));

    // 右上: SAVEボタン(流用元と同じ座標・見た目)
    M5.Display.fillRect(245, 0, 75, 30, TFT_ORANGE);
    M5.Display.setTextColor(TFT_BLACK);
    M5.Display.setTextSize(2);
    M5.Display.setCursor(254, 7);
    M5.Display.print("SAVE");

    if (!s_sdOk) {
      M5.Display.fillRect(0, 220, 320, 20, TFT_RED);
      M5.Display.setTextColor(TFT_WHITE);
      M5.Display.setTextSize(1);
      M5.Display.setCursor(4, 224);
      M5.Display.print("SD MOUNT FAILED - insert card & reset");
    }

    ++s_frames;
  }

  uint32_t now = millis();
  if (now - s_lastReport >= 1000) {
    Serial.printf("fps=%lu heap=%u psram=%u\n", static_cast<unsigned long>(s_frames),
                  ESP.getFreeHeap(), ESP.getFreePsram());
    s_frames = 0;
    s_lastReport = now;
  }
}
