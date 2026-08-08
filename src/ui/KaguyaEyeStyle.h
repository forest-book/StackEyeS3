#pragma once
#include "EyeStyle.h"

// かぐや姫。平時(S0〜S2)は淡いクリームの虹彩と縦の紡錘形の瞳だけの静かな目。
// 発見(S3/S4)すると虹彩がマゼンタに発光し、満月のリングと光の箋が出て、
// 虹彩の中でウサギ2匹が臼を囲んで餅をつき始める。
//
// 瞳の形が丸くない(縦の紡錘形)ため eyestyle::drawPupil は使わず独自に描く。
// 視線は虹彩が大きいぶん kGazeDamp で控えめにしている(虹彩R+振れ幅=白目rx)。
class KaguyaEyeStyle : public IEyeStyle {
 public:
  void render(M5Canvas& c, const EyeFrame& f) const override;
  // 黒背景では赤茶のまぶたライン・まつげが見えないので、地色を淡い肌色にする
  uint16_t backdrop(uint16_t bgColor) const override;
};
