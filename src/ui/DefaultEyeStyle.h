#pragma once
#include "EyeStyle.h"

// MVP からの標準の目。白目・瞳・ハイライト2点・上下まぶただけのシンプルな見た目。
class DefaultEyeStyle : public IEyeStyle {
 public:
  void render(M5Canvas& c, const EyeFrame& f) const override;
};
