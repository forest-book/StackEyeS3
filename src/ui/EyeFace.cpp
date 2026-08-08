#include "EyeFace.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "../config.h"  // GAZE_MIRROR_X

namespace {
constexpr float kPi = 3.14159265358979323846f;

float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

// 0..1 -> 0..1 のイーズイン・アウト(3t^2-2t^3)
float smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

float lerpf(float a, float b, float t) { return a + (b - a) * t; }

// アイドル系の微動(sin, 0.2Hz, 振幅6px)。XYで位相を90度ずらす。
float idleJitterX(float tSec) { return 6.0f * sinf(2.0f * kPi * 0.2f * tSec); }
float idleJitterY(float tSec) {
  return 6.0f * sinf(2.0f * kPi * 0.2f * tSec + kPi * 0.5f);
}

float scaleForState(State s) {
  switch (s) {
    case State::S3_FOUND:
      return 1.15f;
    case State::S4_HOLD:
      return 1.10f;
    default:
      return 1.0f;
  }
}

bool blinkEnabledForState(State s) {
  return s == State::S0_IDLE || s == State::S1_SELECT || s == State::S2_SEARCH;
}

}  // namespace

bool EyeFace::begin(M5GFX* display) {
  display_ = display;
  canvas_.setColorDepth(16);
  canvas_.setPsram(true);
  void* buf = canvas_.createSprite(320, 240);
  return buf != nullptr;
}

void EyeFace::setState(State s, uint32_t nowMs) {
  // 遷移直前に描画していたオフセット/スケールをsrcとして保持(S3/S4のlerp連続性)
  srcOffsetX_ = lastOffsetX_;
  srcOffsetY_ = lastOffsetY_;
  scaleStart_ = currentScale_;

  state_ = s;
  stateStartMs_ = nowMs;

  // まばたきタイマ・上まぶたをリセット
  blinking_ = false;
  scheduleNextBlink(nowMs);
}

void EyeFace::setGaze(float cx, float cy) {
  gazeCx_ = clampf(cx, 0.0f, 1.0f);
  gazeCy_ = clampf(cy, 0.0f, 1.0f);
}

float EyeFace::gazeOffsetX() const {
  return (gazeCx_ - 0.5f) * 2.0f * kGazeRangeX * (GAZE_MIRROR_X ? -1.0f : 1.0f);
}

float EyeFace::gazeOffsetY() const {
  return (gazeCy_ - 0.5f) * 2.0f * kGazeRangeY;
}

void EyeFace::scheduleNextBlink(uint32_t nowMs) {
  uint32_t minMs = 0, maxMs = 0;
  switch (state_) {
    case State::S0_IDLE:
    case State::S1_SELECT:
      minMs = 3000;
      maxMs = 5000;
      break;
    case State::S2_SEARCH:
      minMs = 5000;
      maxMs = 7000;
      break;
    default:
      // S3/S4はまばたき無効(見開き)
      nextBlinkMs_ = UINT32_MAX;
      return;
  }
  uint32_t span = maxMs - minMs + 1;
  nextBlinkMs_ = nowMs + minMs + (esp_random() % span);
}

float EyeFace::updateBlinkUpperLid(uint32_t nowMs) {
  if (!blinkEnabledForState(state_)) {
    blinking_ = false;
    return 0.0f;
  }

  if (!blinking_ && nowMs >= nextBlinkMs_) {
    blinking_ = true;
    blinkStartMs_ = nowMs;
  }

  if (!blinking_) return 0.0f;

  uint32_t elapsed = nowMs - blinkStartMs_;
  if (elapsed >= kBlinkHalfMs * 2) {
    blinking_ = false;
    scheduleNextBlink(nowMs);
    return 0.0f;
  }
  if (elapsed < kBlinkHalfMs) {
    return static_cast<float>(elapsed) / static_cast<float>(kBlinkHalfMs);
  }
  return 1.0f - static_cast<float>(elapsed - kBlinkHalfMs) / static_cast<float>(kBlinkHalfMs);
}

void EyeFace::drawLowerEyelid(int cx, int cy, int rx, int ry, float coverage,
                               uint16_t bgColor) {
  if (coverage <= 0.0f || ry <= 0) return;

  // 楕円の高さの `coverage` 割合だけ下から覆う
  float dyTop = ry * (1.0f - 2.0f * coverage);
  int lidTopY = cy + static_cast<int>(lroundf(dyTop));
  int lidBottomY = cy + ry;
  int lidH = lidBottomY - lidTopY;
  if (lidH <= 0) return;

  canvas_.fillRect(cx - rx, lidTopY, 2 * rx, lidH, bgColor);

  // 上端に白目色の縁取り線を引いて「にっこり」感を出す
  float ratio = clampf(dyTop / static_cast<float>(ry), -1.0f, 1.0f);
  float halfW = rx * sqrtf(std::max(0.0f, 1.0f - ratio * ratio));
  int hw = static_cast<int>(lroundf(halfW));
  if (hw > 0) {
    canvas_.fillRect(cx - hw, lidTopY, 2 * hw, 2, TFT_WHITE);
  }
}

void EyeFace::draw(uint32_t nowMs, uint16_t bgColor) {
  canvas_.fillSprite(bgColor);

  uint32_t tMsU = nowMs - stateStartMs_;
  float tMs = static_cast<float>(tMsU);
  float tSec = tMs / 1000.0f;

  // --- スケール(状態遷移でイージング) ---
  float scaleFrac = smoothstep(clampf(tMs / static_cast<float>(kScaleEaseMs), 0.0f, 1.0f));
  float scale = lerpf(scaleStart_, scaleForState(state_), scaleFrac);

  // --- 瞳オフセット(状態ごとの連続アニメ) ---
  float offsetX = 0.0f, offsetY = 0.0f;
  switch (state_) {
    case State::S0_IDLE:
      offsetX = idleJitterX(tSec);
      offsetY = idleJitterY(tSec);
      break;
    case State::S1_SELECT:
      offsetX = idleJitterX(tSec);
      offsetY = 30.0f + idleJitterY(tSec);
      break;
    case State::S2_SEARCH:
      offsetX = sinf(2.0f * kPi * tMs / 1600.0f) * 55.0f +
                sinf(2.0f * kPi * tMs / 2700.0f) * 8.0f;
      offsetY = sinf(2.0f * kPi * tMs / 2100.0f) * 10.0f;
      break;
    case State::S3_FOUND: {
      float frac = smoothstep(clampf(tMs / static_cast<float>(kS3GazeMoveMs), 0.0f, 1.0f));
      offsetX = lerpf(srcOffsetX_, gazeOffsetX(), frac);
      offsetY = lerpf(srcOffsetY_, gazeOffsetY(), frac);
      break;
    }
    case State::S4_HOLD: {
      float frac = smoothstep(clampf(tMs / static_cast<float>(kS4SettleMs), 0.0f, 1.0f));
      offsetX = lerpf(srcOffsetX_, 0.0f, frac);
      offsetY = lerpf(srcOffsetY_, -10.0f, frac);
      break;
    }
  }

  // 可動範囲にクランプ(S2の合成振幅は最大63pxとなり得るため、白目からの
  // はみ出しを防ぐ安全策として全状態共通で適用。スケール適用前の論理オフセットに
  // 対して行うため、S3/S4のスケール1.15/1.10でも境界比率は保たれる)。
  offsetX = std::clamp(offsetX, -kGazeRangeX, kGazeRangeX);
  offsetY = std::clamp(offsetY, -kGazeRangeY, kGazeRangeY);

  lastOffsetX_ = offsetX;
  lastOffsetY_ = offsetY;
  currentScale_ = scale;

  int rx = static_cast<int>(lroundf(kEyeRx * scale));
  int ry = static_cast<int>(lroundf(kEyeRy * scale));
  int pr = static_cast<int>(lroundf(kPupilR * scale));

  // 白目
  canvas_.fillEllipse(kCenterX, kCenterY, rx, ry, TFT_WHITE);

  // 瞳+ハイライト
  int px = kCenterX + static_cast<int>(lroundf(offsetX * scale));
  int py = kCenterY + static_cast<int>(lroundf(offsetY * scale));
  canvas_.fillCircle(px, py, pr, TFT_BLACK);
  canvas_.fillCircle(px + static_cast<int>(lroundf(kHi1OffX * scale)),
                      py + static_cast<int>(lroundf(kHi1OffY * scale)),
                      static_cast<int>(lroundf(kHi1R * scale)), TFT_WHITE);
  canvas_.fillCircle(px + static_cast<int>(lroundf(kHi2OffX * scale)),
                      py + static_cast<int>(lroundf(kHi2OffY * scale)),
                      static_cast<int>(lroundf(kHi2R * scale)), TFT_WHITE);

  // 上まぶた(まばたき)
  float eyelidUpper = updateBlinkUpperLid(nowMs);
  if (eyelidUpper > 0.0f) {
    int lidH = static_cast<int>(lroundf(eyelidUpper * 2.0f * ry));
    canvas_.fillRect(kCenterX - rx, kCenterY - ry, 2 * rx, lidH, bgColor);
  }

  // 下まぶた(S4のドヤ顔笑い目)
  if (state_ == State::S4_HOLD) {
    float lidFrac = smoothstep(clampf(tMs / static_cast<float>(kS4LidEaseMs), 0.0f, 1.0f));
    drawLowerEyelid(kCenterX, kCenterY, rx, ry, kS4LidCoverage * lidFrac, bgColor);
  }
}

M5Canvas& EyeFace::canvas() { return canvas_; }

// canvas_はdisplay_を親に持たず生成しているため、転送先を明示指定する
// (canvas_.pushSprite(0,0) は_parent==nullptrのため何も描画しない)。
void EyeFace::push() { canvas_.pushSprite(display_, 0, 0); }
