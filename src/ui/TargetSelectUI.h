#pragma once
#include <M5Unified.h>
#include <cstdint>

#include "EyeTheme.h"

struct TargetItem {
  uint8_t labelId;
  const char* name;  // ASCII(例: "M5StickC Plus")
};

// S1のタッチ命中結果。品目ボタンとテーマ切替ボタンで扱いが違うため列挙で返す。
enum class SelectHit : uint8_t {
  NONE = 0,      // ボタン外(S1では無視する)
  ITEM,          // 品目ボタン。labelOutに品目のlabelIdが入る
  THEME_TOGGLE,  // 目のテーマ切替ボタン
};

// S1のターゲット選択リスト。EyeFaceのcanvasに重ね描きする。
class TargetSelectUI {
 public:
  void setItems(const TargetItem* items, size_t count);  // 配列は呼び出し側が保持
  void setTheme(EyeTheme t) { theme_ = t; }              // ボタンのラベル表示用
  // S1の間、eye.draw()の後・push()の前に呼ぶ
  void draw(M5Canvas& canvas, uint32_t nowMs);
  // タッチ座標の命中判定。ITEMのときだけlabelOutを設定する
  SelectHit hitTest(int x, int y, uint8_t& labelOut) const;

 private:
  const TargetItem* items_ = nullptr;
  size_t count_ = 0;
  EyeTheme theme_ = EyeTheme::STANDARD;
};
