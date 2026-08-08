#include <M5Unified.h>

#include "config.h"
#include "StateMachine.h"     // lib/stackeye_logic
#include "DetectionFilter.h"  // lib/stackeye_logic
#include "detect/DummyDetector.h"
#include "detect/IDetector.h"
#include "ui/EyeFace.h"
#include "ui/Notifier.h"
#include "ui/TargetSelectUI.h"

static EyeFace s_eye;
static Notifier s_notifier;
static TargetSelectUI s_selectUi;
static StateMachine s_sm;
static DetectionFilter s_filter(DETECT_THRESHOLD, DETECT_FRAMES, DETECT_GAP_RESET_MS);
static DummyDetector s_dummyDetector;
static IDetector* s_detector = &s_dummyDetector;  // M2でUSE_DUMMY_DETECTORによりEIDetectorへ切替予定

static const TargetItem kItems[] = {{0, "M5StickC Plus"}};
static uint8_t s_targetLabel = 0;
static uint32_t s_stateEnteredMs = 0;
static uint32_t s_pressStartMs = 0;
static bool s_dimmed = false;

// fps計測(既存デモと同じ: シリアル接続なしでも画面表示で確認できるようにする)
static uint32_t s_frames = 0;
static uint32_t s_lastReport = 0;
static uint32_t s_lastFps = 0;

// Actionビットマスクの解釈(ハード操作はすべてここ=Core1)
static void applyActions(Actions a, uint32_t now, const Detection* confirmed) {
  if (a & ACT_PLAY_SELECT_SOUND) s_notifier.playSelectSound();
  if (a & ACT_RESET_FILTER) s_filter.reset();
  if (a & ACT_START_FOUND_EFFECT) {
    if (confirmed) s_eye.setGaze(confirmed->cx, confirmed->cy);
    s_notifier.startFoundEffect(now);
  }
  if (a & ACT_DIM_SCREEN) {
    M5.Display.setBrightness(40);
    s_dimmed = true;
  }
}

// 状態遷移の後処理(状態が変わったときだけ呼ぶ)
static void onStateChanged(State s, uint32_t now) {
  s_eye.setState(s, now);
  s_stateEnteredMs = now;
  if (s_dimmed) {
    M5.Display.setBrightness(255);  // 輝度復帰
    s_dimmed = false;
  }
  Serial.printf("state -> %d\n", (int)s);
}

// イベント発行ヘルパ: handleEvent→Action適用→状態変化検知
static void dispatchEvent(Event e, uint32_t now, const Detection* confirmed = nullptr) {
  State before = s_sm.state();
  Actions a = s_sm.handleEvent(e);
  applyActions(a, now, confirmed);
  if (s_sm.state() != before) onStateChanged(s_sm.state(), now);
}

void setup() {
  auto cfg = M5.config();
  cfg.serial_baudrate = 115200;
  M5.begin(cfg);
  M5.Speaker.setVolume(255);

  if (!s_eye.begin(&M5.Display)) {
    Serial.println("EyeFace begin FAILED");
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.setCursor(4, 4);
    M5.Display.println("EyeFace begin FAILED");
    for (;;) delay(100);
  }

  s_selectUi.setItems(kItems, 1);
  s_detector->begin();

  uint32_t now = millis();
  s_eye.setState(State::S0_IDLE, now);
  s_stateEnteredMs = now;
  Serial.println("StackEye M1: integrated (dummy detector)");
}

void loop() {
  M5.update();
  const uint32_t now = millis();
  const State cur = s_sm.state();

  // --- タッチ入力 → イベント ---
  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    s_pressStartMs = now;
    if (cur == State::S0_IDLE) {
      dispatchEvent(Event::TOUCH, now);
    } else if (cur == State::S1_SELECT) {
      uint8_t label;
      if (s_selectUi.hitTest(t.x, t.y, label)) {
        s_targetLabel = label;
        dispatchEvent(Event::ITEM_SELECTED, now);
      }
      // ボタン外のタッチはS1では無視(実機フロー準拠)
    }
  }
  if (t.wasReleased() && cur == State::S4_HOLD) {
    uint32_t dur = now - s_pressStartMs;
    dispatchEvent(dur >= LONG_PRESS_MS ? Event::LONG_PRESS : Event::TOUCH, now);
  }

  // --- 検出 → デバウンス → 確定イベント(S2のみ) ---
  Detection d;
  if (s_detector->poll(d)) {
    if (s_sm.state() == State::S2_SEARCH) {
      Detection confirmed;
      if (s_filter.update(d, s_targetLabel, confirmed)) {
        Serial.printf("confirmed: conf=%.2f cx=%.2f cy=%.2f\n", confirmed.confidence,
                      confirmed.cx, confirmed.cy);
        dispatchEvent(Event::DETECTION_CONFIRMED, now, &confirmed);
      }
    }
  }

  // --- タイマーイベント ---
  // justFinished()は読むとクリアされるため、loop内でここ1回だけ呼ぶ。
  if (s_notifier.justFinished() && s_sm.state() == State::S3_FOUND) {
    dispatchEvent(Event::FOUND_ANIM_DONE, now);
  }
  if (s_sm.state() == State::S0_IDLE && !s_dimmed && (now - s_stateEnteredMs) >= IDLE_DIM_MS) {
    dispatchEvent(Event::TICK_3MIN_IDLE, now);  // 状態は変わらずDIMのみ
  }

  // --- 描画 ---
  uint16_t bg = TFT_BLACK;
  s_notifier.update(now, bg);
  s_eye.draw(now, bg);
  if (s_sm.state() == State::S1_SELECT) s_selectUi.draw(s_eye.canvas(), now);
  {
    auto& c = s_eye.canvas();
    c.setTextSize(2);
    c.setTextColor(TFT_DARKGREY);
    c.setCursor(4, 4);
    c.printf("fps:%lu S%d", (unsigned long)s_lastFps, (int)s_sm.state());
  }
  s_eye.push();
  ++s_frames;

  if (now - s_lastReport >= 1000) {
    s_lastFps = s_frames;
    Serial.printf("fps=%lu heap=%u psram=%u\n", (unsigned long)s_frames, ESP.getFreeHeap(),
                  ESP.getFreePsram());
    s_frames = 0;
    s_lastReport = now;
  }
}
