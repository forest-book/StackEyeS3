#pragma once
#include <M5Unified.h>
#include <cstdint>

struct TargetItem {
  uint8_t labelId;
  const char* name;  // ASCII(例: "M5StickC Plus")
};

// S1のターゲット選択リスト。EyeFaceのcanvasに重ね描きする。
class TargetSelectUI {
 public:
  void setItems(const TargetItem* items, size_t count);  // 配列は呼び出し側が保持
  // S1の間、eye.draw()の後・push()の前に呼ぶ
  void draw(M5Canvas& canvas, uint32_t nowMs);
  // タッチ座標が品目ボタンに命中したらtrueを返しlabelOutに設定
  bool hitTest(int x, int y, uint8_t& labelOut) const;

 private:
  const TargetItem* items_ = nullptr;
  size_t count_ = 0;
};
