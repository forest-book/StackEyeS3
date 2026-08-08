#include "DummyDetector.h"

#include <Arduino.h>  // millis(), esp_random()

namespace {
// [0.0, 1.0) の一様乱数
float randUnit() {
  return (esp_random() % 100000UL) / 100000.0f;
}

float clamp01(float v) {
  if (v < 0.0f) return 0.0f;
  if (v > 1.0f) return 1.0f;
  return v;
}
}  // namespace

bool DummyDetector::begin() {
  hasLastFrame_ = false;
  burstFramesLeft_ = 0;
  scheduleNextBurst(millis());
  return true;
}

bool DummyDetector::poll(Detection& out) {
  const uint32_t now = millis();
  if (hasLastFrame_ && (now - lastFrameMs_) < kFrameIntervalMs) {
    return false;  // まだ次フレームの生成時刻でない
  }
  hasLastFrame_ = true;
  lastFrameMs_ = now;

  out.timestampMs = now;
  out.labelId = 0;

  if (burstFramesLeft_ == 0 && now >= nextBurstMs_) {
    // バースト開始: 中心座標を固定し、次の数フレームは有効検出として返す
    burstFramesLeft_ = kBurstFrames;
    burstCx_ = randUnit();
    burstCy_ = randUnit();
  }

  if (burstFramesLeft_ > 0) {
    out.found = true;
    out.confidence = 0.85f + randUnit() * 0.10f;  // 0.85〜0.95
    out.cx = clamp01(burstCx_ + (randUnit() * 2.0f - 1.0f) * kBurstJitter);
    out.cy = clamp01(burstCy_ + (randUnit() * 2.0f - 1.0f) * kBurstJitter);

    --burstFramesLeft_;
    if (burstFramesLeft_ == 0) {
      scheduleNextBurst(now);  // バースト終了、次回のバースト時刻を再抽選
    }
  } else {
    out.found = false;
    out.confidence = 0.0f;
    out.cx = 0.5f;
    out.cy = 0.5f;
  }

  return true;
}

void DummyDetector::scheduleNextBurst(uint32_t nowMs) {
  const uint32_t span = kBurstGapMaxMs - kBurstGapMinMs;
  const uint32_t delta = kBurstGapMinMs + (esp_random() % (span + 1));
  nextBurstMs_ = nowMs + delta;
}
