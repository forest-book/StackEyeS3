#pragma once
#include "EyeStyle.h"

// 平成ギャル。極太アイライン(目尻跳ね上げ)+上下つけまつげ+青→ピンクの
// ラメアイシャドウ。瞳・ハイライトはDEFAULTと共通(カラコンは入れない)。
class GyaruEyeStyle : public IEyeStyle {
 public:
  void render(M5Canvas& c, const EyeFrame& f) const override;
  // 黒背景では黒のアイライン/まつげが見えないので、地色を日焼け肌に差し替える
  uint16_t backdrop(uint16_t bgColor) const override;
};
