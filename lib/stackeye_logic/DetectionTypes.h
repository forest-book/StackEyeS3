#pragma once
#include <cstdint>

// 検知結果(IDetector実装がフレーム毎に生成する。仕様§10のモジュール間IF)
struct Detection {
  bool     found = false;
  uint8_t  labelId = 0;          // 0 = 品目1: M5StickC Plus
  float    confidence = 0.0f;    // 0.0〜1.0
  float    cx = 0.5f, cy = 0.5f; // 中心座標(入力画像座標系で0.0〜1.0に正規化)
  uint32_t timestampMs = 0;
};
