#include "Camera.h"
#include <M5Unified.h>

bool CameraInit() {
  // 内部I2C(G12/G11)をSCCBと共有するための公式手順。
  // release後もM5Unifiedはトランザクション毎にバスを再取得する。
  M5.In_I2C.release();

  camera_config_t c = {};
  c.pin_pwdn = -1;
  c.pin_reset = -1;
  c.pin_xclk = -1;  // CoreS3はXCLK結線なし(基板側供給)
  c.pin_sccb_sda = 12;
  c.pin_sccb_scl = 11;
  c.pin_d0 = 39; c.pin_d1 = 40; c.pin_d2 = 41; c.pin_d3 = 42;
  c.pin_d4 = 15; c.pin_d5 = 16; c.pin_d6 = 48; c.pin_d7 = 47;
  c.pin_vsync = 46; c.pin_href = 38; c.pin_pclk = 45;
  c.xclk_freq_hz = 20000000;
  c.ledc_timer = LEDC_TIMER_0;
  c.ledc_channel = LEDC_CHANNEL_0;
  c.pixel_format = PIXFORMAT_RGB565;
  c.frame_size = FRAMESIZE_QVGA;  // 320x240
  // fbは内部DRAMに置く(1枚150KB)。PSRAM配置だと推論のflash/PSRAMトラフィックと
  // 帯域競合してフレーム欠落(cam_hal: FB-OVF/FB-SIZE mismatch)→ヒープ破壊→
  // リブートループが発生した(M2実測)。DRAM直置きでカメラ経路からPSRAMを排除する。
  c.fb_count = 1;  // DRAMに2枚は入らない。GRAB_WHEN_EMPTY+1枚で運用
  c.fb_location = CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  c.sccb_i2c_port = -1;

  esp_err_t err = esp_camera_init(&c);
  if (err != ESP_OK) {
    Serial.printf("esp_camera_init failed: 0x%x\n", err);
    return false;
  }
  return true;
}
