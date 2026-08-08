#include "EyeStyle.h"

#include <algorithm>
#include <cmath>

namespace {
// 瞳のハイライト(EyeFace.h から移設)。アニメ計算に関与しない純粋な見た目の値
// なので描画側に置く。テーマ間で共通(ギャルもカラコンは入れない)。
constexpr int kHi1OffX = -15;
constexpr int kHi1OffY = -15;
constexpr int kHi1R    = 12;
constexpr int kHi2OffX = 10;
constexpr int kHi2OffY = 8;
constexpr int kHi2R    = 6;

int scaled(int v, float s) { return static_cast<int>(lroundf(v * s)); }
}  // namespace

namespace eyestyle {

float ellipseHalfWidth(float rx, float ry, float dy) {
  if (ry <= 0.0f) return 0.0f;
  const float ratio = dy / ry;
  if (ratio <= -1.0f || ratio >= 1.0f) return 0.0f;
  return rx * sqrtf(std::max(0.0f, 1.0f - ratio * ratio));
}

uint16_t lerp565(uint16_t a, uint16_t b, float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  const int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
  const int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
  const int r = ar + static_cast<int>(lroundf((br - ar) * t));
  const int g = ag + static_cast<int>(lroundf((bg - ag) * t));
  const int bl = ab + static_cast<int>(lroundf((bb - ab) * t));
  return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}

int upperLidY(const EyeFrame& f) {
  return f.cy - f.ry + static_cast<int>(lroundf(f.upperLidFrac * 2.0f * f.ry));
}

void drawSclera(M5Canvas& c, const EyeFrame& f) {
  c.fillEllipse(f.cx, f.cy, f.rx, f.ry, TFT_WHITE);
}

void drawPupil(M5Canvas& c, const EyeFrame& f) {
  c.fillCircle(f.pupilX, f.pupilY, f.pupilR, TFT_BLACK);
  c.fillCircle(f.pupilX + scaled(kHi1OffX, f.scale), f.pupilY + scaled(kHi1OffY, f.scale),
               scaled(kHi1R, f.scale), TFT_WHITE);
  c.fillCircle(f.pupilX + scaled(kHi2OffX, f.scale), f.pupilY + scaled(kHi2OffY, f.scale),
               scaled(kHi2R, f.scale), TFT_WHITE);
}

void drawUpperLid(M5Canvas& c, const EyeFrame& f) {
  if (f.upperLidFrac <= 0.0f) return;
  const int lidH = static_cast<int>(lroundf(f.upperLidFrac * 2.0f * f.ry));
  if (lidH <= 0) return;
  c.fillRect(f.cx - f.rx, f.cy - f.ry, 2 * f.rx, lidH, f.bgColor);
}

void drawLowerLid(M5Canvas& c, const EyeFrame& f) {
  if (f.lowerLidCoverage <= 0.0f || f.ry <= 0) return;

  // 楕円の高さの `lowerLidCoverage` 割合だけ下から覆う
  const float dyTop = f.ry * (1.0f - 2.0f * f.lowerLidCoverage);
  const int lidTopY = f.cy + static_cast<int>(lroundf(dyTop));
  const int lidH = (f.cy + f.ry) - lidTopY;
  if (lidH <= 0) return;

  c.fillRect(f.cx - f.rx, lidTopY, 2 * f.rx, lidH, f.bgColor);

  // 上端に白目色の縁取り線を引いて「にっこり」感を出す
  const int hw = static_cast<int>(
      lroundf(ellipseHalfWidth(static_cast<float>(f.rx), static_cast<float>(f.ry), dyTop)));
  if (hw > 0) {
    c.fillRect(f.cx - hw, lidTopY, 2 * hw, 2, TFT_WHITE);
  }
}

}  // namespace eyestyle
