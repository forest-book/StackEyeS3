#include "DetectionFilter.h"

DetectionFilter::DetectionFilter(float threshold, uint8_t requiredFrames, uint32_t gapResetMs)
    : threshold_(threshold), requiredFrames_(requiredFrames), gapResetMs_(gapResetMs) {}

bool DetectionFilter::update(const Detection& d, uint8_t targetLabelId, Detection& confirmedOut) {
  const bool valid = d.found && d.labelId == targetLabelId && d.confidence >= threshold_;

  if (!valid) {
    // 無効フレーム: streakリセット(仕様§4 rule 3)
    streak_ = 0;
    sumCx_ = sumCy_ = sumConf_ = 0.0f;
    return false;
  }

  // 有効フレームが来る前に、既存streakが古すぎる(gapResetMsを超えた)なら先にリセット。
  // このフレーム自身は新streakの1フレーム目になれる(仕様§4 rule 2)。
  if (streak_ > 0 && (d.timestampMs - lastQualifiedMs_) > gapResetMs_) {
    streak_ = 0;
    sumCx_ = sumCy_ = sumConf_ = 0.0f;
  }

  streak_++;
  sumCx_ += d.cx;
  sumCy_ += d.cy;
  sumConf_ += d.confidence;
  lastQualifiedMs_ = d.timestampMs;

  if (streak_ >= requiredFrames_) {
    confirmedOut.found = true;
    confirmedOut.labelId = targetLabelId;
    confirmedOut.cx = sumCx_ / requiredFrames_;
    confirmedOut.cy = sumCy_ / requiredFrames_;
    confirmedOut.confidence = sumConf_ / requiredFrames_;
    confirmedOut.timestampMs = d.timestampMs;
    reset();
    return true;
  }

  return false;
}

void DetectionFilter::reset() {
  streak_ = 0;
  lastQualifiedMs_ = 0;
  sumCx_ = sumCy_ = sumConf_ = 0.0f;
}
