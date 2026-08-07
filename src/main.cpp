#include <M5Unified.h>
#include "config.h"

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Speaker.setVolume(255);  // 仕様§6: デモ会場想定で最大付近
  M5.Display.setTextSize(2);
  M5.Display.println("StackEye M0");
  M5.Display.println("touch -> beep");
  Serial.println("StackEye M0: boot ok");
}

void loop() {
  M5.update();
  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    Serial.printf("touch: x=%d y=%d\n", t.x, t.y);
    // 発見音の仮実装「ピピッ!」(仕様§6: 2kHz 80ms → 2.7kHz 120ms)
    M5.Speaker.tone(FOUND_TONE1_HZ, FOUND_TONE1_MS);
    delay(FOUND_TONE1_MS);  // M5.Speaker.toneは非ブロッキングのため1音目の完了を待つ(M0の仮実装)
    M5.Speaker.tone(FOUND_TONE2_HZ, FOUND_TONE2_MS);
  }
  delay(5);
}
