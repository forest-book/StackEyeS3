#pragma once
#include <cstdint>
#include "DetectionTypes.h"

// デバウンス: threshold以上×requiredFrames連続で確定(仕様§4)。
// 確定した瞬間の呼び出しでのみtrueを返し、confirmedOutに座標平均を格納。
// Arduino API禁止(時刻はDetection.timestampMsで注入される)。
class DetectionFilter {
 public:
  DetectionFilter(float threshold, uint8_t requiredFrames, uint32_t gapResetMs);

  // 推論1フレームごとに呼ぶ(見つからなかったフレームは found=false で呼ぶ)
  bool update(const Detection& d, uint8_t targetLabelId, Detection& confirmedOut);

  void reset();

 private:
  float    threshold_;
  uint8_t  requiredFrames_;
  uint32_t gapResetMs_;
  uint8_t  streak_ = 0;
  uint32_t lastQualifiedMs_ = 0;
  float    sumCx_ = 0.0f, sumCy_ = 0.0f, sumConf_ = 0.0f;
};
