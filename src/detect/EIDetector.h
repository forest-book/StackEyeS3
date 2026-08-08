#pragma once
#include "IDetector.h"

// Edge Impulse FOMO推論(Core0のFreeRTOSタスクで実行)。
// poll()は深さ1キューから最新結果を非ブロッキングで取り出す。
// I2C規約: このクラスはカメラfb取得と推論のみ(SCCB/I2Cは触らない)。
class EIDetector : public IDetector {
 public:
  bool begin() override;             // 前提: CameraInit()済み。キュー生成+Core0タスク起動
  bool poll(Detection& out) override;
  // M2計測用: 直近の推論時間(dsp+classification, ms)。UIスレッドから読むだけ
  uint32_t lastInferenceMs() const { return lastInferMs_; }
  // 推論タスク(Core0)専用: 直近の推論時間を更新する
  void setLastInferenceMs(uint32_t ms) { lastInferMs_ = ms; }

 private:
  volatile uint32_t lastInferMs_ = 0;
  // キューハンドル等は実装裁量
};
