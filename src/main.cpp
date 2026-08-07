#include <M5Unified.h>
#include "config.h"
#include "ui/EyeFace.h"

static EyeFace s_eye;
static State s_demoStates[] = {State::S0_IDLE, State::S1_SELECT, State::S2_SEARCH,
                               State::S3_FOUND, State::S4_HOLD};
static size_t s_stateIdx = 0;
static uint32_t s_frames = 0, s_lastReport = 0;

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  M5.Speaker.setVolume(255);
  if (!s_eye.begin(&M5.Display)) {
    Serial.println("EyeFace begin FAILED");
    for (;;) delay(100);
  }
  s_eye.setState(State::S0_IDLE, millis());
  Serial.println("StackEye M1 eye demo: touch=next state");
}

void loop() {
  M5.update();
  uint32_t now = millis();

  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    s_stateIdx = (s_stateIdx + 1) % 5;
    State s = s_demoStates[s_stateIdx];
    if (s == State::S3_FOUND) {
      // 乱数の視線ターゲットで発見演出を確認
      float cx = (esp_random() % 100) / 100.0f;
      float cy = (esp_random() % 100) / 100.0f;
      s_eye.setGaze(cx, cy);
      Serial.printf("gaze: %.2f, %.2f\n", cx, cy);
    }
    s_eye.setState(s, now);
    Serial.printf("state -> %d\n", (int)s);
  }

  s_eye.draw(now, TFT_BLACK);
  s_eye.push();
  ++s_frames;

  if (now - s_lastReport >= 1000) {
    Serial.printf("fps=%lu heap=%u psram=%u\n", (unsigned long)s_frames,
                  ESP.getFreeHeap(), ESP.getFreePsram());
    s_frames = 0;
    s_lastReport = now;
  }
}
