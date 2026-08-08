#pragma once
#include "DetectionTypes.h"  // lib/stackeye_logic

// 検知結果を返すモジュールの抽象IF(仕様§10: UnitV2等への差し替えを想定)
class IDetector {
 public:
  virtual ~IDetector() = default;
  virtual bool begin() = 0;
  // 非ブロッキング。新しい推論結果が1フレーム分あればtrueを返しoutに格納。
  // 「見つからなかったフレーム」も found=false で返す(デバウンスのリセットに必要)。
  virtual bool poll(Detection& out) = 0;
};
