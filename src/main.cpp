#include <M5Unified.h>
#include <esp_heap_caps.h>

#include "config.h"
#include "StateMachine.h"     // lib/stackeye_logic
#include "DetectionFilter.h"  // lib/stackeye_logic
#include "camera/Camera.h"
#include "detect/DummyDetector.h"
#include "detect/EIDetector.h"
#include "detect/IDetector.h"
#include "settings/ThemeStore.h"
#include "ui/EyeFace.h"
#include "ui/EyeTheme.h"
#include "ui/Notifier.h"
#include "ui/TargetSelectUI.h"

static EyeFace s_eye;
static Notifier s_notifier;
static TargetSelectUI s_selectUi;
static StateMachine s_sm;
static DetectionFilter s_filter(DETECT_THRESHOLD, DETECT_FRAMES, DETECT_GAP_RESET_MS);
static DummyDetector s_dummyDetector;
static EIDetector s_eiDetector;
// 検出器切替(仕様§10: 差し替え可能性の維持のため両実装ともビルドに含める)
static IDetector* s_detector = USE_DUMMY_DETECTOR
    ? static_cast<IDetector*>(&s_dummyDetector)
    : static_cast<IDetector*>(&s_eiDetector);

static const TargetItem kItems[] = {{0, "M5StickC Plus"}};
static uint8_t s_targetLabel = 0;
static uint32_t s_stateEnteredMs = 0;
static uint32_t s_pressStartMs = 0;
static State s_pressStartState = State::S0_IDLE;
static bool s_dimmed = false;
static EyeTheme s_theme = EyeTheme::STANDARD;

// 目のテーマを関係する3箇所へ一括適用する。
// テーマ変更は状態遷移ではないのでStateMachineにイベントは足さない
// (onStateChanged()がsetBrightness()を直接呼んでいるのと同じ扱い)。
static void applyTheme(EyeTheme t) {
  s_theme = t;
  s_eye.setTheme(t);
  s_notifier.setTheme(t);
  s_selectUi.setTheme(t);
}

// fps計測(既存デモと同じ: シリアル接続なしでも画面表示で確認できるようにする)
static uint32_t s_frames = 0;
static uint32_t s_lastReport = 0;
static uint32_t s_lastFps = 0;

// M2ゲート計測用(S2_SEARCH中のみ画面表示。fpsと同じ1秒集計の仕組み)
static Detection s_lastPoll;        // 直近poll結果(filterに渡す前にコピーして保持)
static uint32_t  s_detFrames = 0;   // poll()がtrueを返した回数(直近の集計区間)
static float     s_lastDetRate = 0.0f;  // 直近1秒間の検出フレームレート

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
  Serial.printf("state -> %d t=%lu\n", (int)s, static_cast<unsigned long>(now));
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
  applyTheme(ThemeStore::load());  // 前回選んだ目のテーマを復元

  if (!USE_DUMMY_DETECTOR) {
    if (!CameraInit()) {
      Serial.println("CameraInit FAILED");
      M5.Display.setTextSize(2);
      M5.Display.setTextColor(TFT_RED);
      M5.Display.setCursor(4, 4);
      M5.Display.println("CAMERA INIT FAILED");
      for (;;) {
        M5.update();
        delay(100);
      }
    }
  }
  if (!s_detector->begin()) {
    Serial.println("Detector begin FAILED");
    M5.Display.setTextSize(2);
    M5.Display.setTextColor(TFT_RED);
    M5.Display.setCursor(4, 4);
    M5.Display.println("DETECTOR INIT FAILED");
    for (;;) {
      M5.update();
      delay(100);
    }
  }

  uint32_t now = millis();
  s_eye.setState(State::S0_IDLE, now);
  s_stateEnteredMs = now;
  Serial.printf("StackEye M2: integrated (%s) eye=%s\n",
                USE_DUMMY_DETECTOR ? "dummy detector" : "EIDetector",
                eyeThemeName(s_theme));
}

void loop() {
  M5.update();
  const uint32_t now = millis();
  const State cur = s_sm.state();

  // --- タッチ入力 → イベント ---
  auto t = M5.Touch.getDetail();
  if (t.wasPressed()) {
    s_pressStartMs = now;
    s_pressStartState = cur;
    if (cur == State::S0_IDLE) {
      dispatchEvent(Event::TOUCH, now);
    } else if (cur == State::S1_SELECT) {
      uint8_t label = 0;
      switch (s_selectUi.hitTest(t.x, t.y, label)) {
        case SelectHit::ITEM:
          s_targetLabel = label;
          dispatchEvent(Event::ITEM_SELECTED, now);
          break;
        case SelectHit::THEME_TOGGLE:
          applyTheme(nextEyeTheme(s_theme));
          ThemeStore::save(s_theme);
          s_notifier.playSelectSound();
          Serial.printf("eye theme -> %s\n", eyeThemeName(s_theme));
          break;
        case SelectHit::NONE:
          break;  // ボタン外のタッチはS1では無視(実機フロー準拠)
      }
    }
  }
  if (t.wasReleased() && cur == State::S4_HOLD && s_pressStartState == State::S4_HOLD) {
    uint32_t dur = now - s_pressStartMs;
    dispatchEvent(dur >= LONG_PRESS_MS ? Event::LONG_PRESS : Event::TOUCH, now);
  }

  // --- 検出 → デバウンス → 確定イベント(S2のみ) ---
  Detection d;
  if (s_detector->poll(d)) {
    s_lastPoll = d;  // M2オーバーレイ用に保持(filterに渡す前にコピー)
    ++s_detFrames;
    if (s_sm.state() == State::S2_SEARCH) {
      Detection confirmed;
      if (s_filter.update(d, s_targetLabel, confirmed)) {
        Serial.printf("confirmed: t=%lu conf=%.2f cx=%.2f cy=%.2f\n",
                      static_cast<unsigned long>(confirmed.timestampMs),
                      confirmed.confidence, confirmed.cx, confirmed.cy);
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
    // M2ゲート計測用オーバーレイ(S2_SEARCH中のみ。シリアル不安定時の実機確認用)
    if (s_sm.state() == State::S2_SEARCH) {
      c.setCursor(4, 24);
      if (s_lastPoll.found) {
        c.printf("c:%.2f %.1f/s", s_lastPoll.confidence, (double)s_lastDetRate);
      } else {
        c.printf("c:--- %.1f/s", (double)s_lastDetRate);
      }
      if (!USE_DUMMY_DETECTOR) {
        c.printf(" t:%lums", (unsigned long)s_eiDetector.lastInferenceMs());
      }
    }
  }
  s_eye.push();
  ++s_frames;

  if (now - s_lastReport >= 1000) {
    s_lastFps = s_frames;
    s_lastDetRate = s_detFrames * 1000.0f / static_cast<float>(now - s_lastReport);
    Serial.printf("fps=%lu heap=%u min=%u psram=%u\n", (unsigned long)s_frames, ESP.getFreeHeap(),
                  heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL), ESP.getFreePsram());
    s_frames = 0;
    s_detFrames = 0;
    s_lastReport = now;
  }
}
