#pragma once
#include "IDetector.h"

// M1用: 実推論の代わりに乱数で検出イベントを生成する。
// 約150ms間隔(推論7fps相当)でDetectionを生成し、通常はfound=false。
// 5〜10秒ごとに「3フレーム連続の有効検出バースト」を発生させる
// (信頼度0.85〜0.95、中心座標はバースト内でほぼ一定±0.03)。
class DummyDetector : public IDetector {
 public:
  bool begin() override;
  bool poll(Detection& out) override;

 private:
  static constexpr uint32_t kFrameIntervalMs = 150;
  static constexpr uint8_t  kBurstFrames = 3;
  static constexpr uint32_t kBurstGapMinMs = 5000;
  static constexpr uint32_t kBurstGapMaxMs = 10000;
  static constexpr float    kBurstJitter = 0.03f;

  bool     hasLastFrame_ = false;
  uint32_t lastFrameMs_ = 0;

  uint32_t nextBurstMs_ = 0;
  uint8_t  burstFramesLeft_ = 0;
  float    burstCx_ = 0.5f;
  float    burstCy_ = 0.5f;

  void scheduleNextBurst(uint32_t nowMs);
};
