#include "EyeStyle.h"

#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979323846f;

int ri(float v) { return static_cast<int>(lroundf(v)); }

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

void ellipsePointNormal(float rx, float ry, float deg, float& px, float& py, float& nx,
                        float& ny) {
  const float th = deg * kPi / 180.0f;
  const float c = cosf(th), s = sinf(th);
  px = rx * c;
  py = -ry * s;  // 画面座標は下が正
  // x²/rx² + y²/ry² = 1 の法線 ∝ (x/rx², y/ry²)
  nx = (rx > 0.0f) ? c / rx : 0.0f;
  ny = (ry > 0.0f) ? -s / ry : 0.0f;
  const float n = sqrtf(nx * nx + ny * ny);
  if (n > 0.0f) {
    nx /= n;
    ny /= n;
  }
}

void drawLash(M5Canvas& c, int cx, int cy, float rx, float ry, float deg, float len, float rootW,
              float taper, float tilt, float lidY, uint16_t color) {
  float px, py, nx, ny;
  ellipsePointNormal(rx, ry, deg, px, py, nx, ny);

  const float sinAbs = fabsf(sinf(deg * kPi / 180.0f));
  const float l = len * (1.0f - taper * sinAbs);
  if (l <= 0.0f) return;

  const float bx = cx + px;
  float by = cy + py;
  by += std::max(0.0f, lidY - by);

  const float tipX = bx + nx * l + tilt * l;
  const float tipY = by + ny * l;

  // 接線方向 = 法線の90度回転。根本の幅をこの方向に取る
  const float tx = -ny, ty = nx;
  c.fillTriangle(ri(bx + tx * rootW * 0.5f), ri(by + ty * rootW * 0.5f),
                 ri(bx - tx * rootW * 0.5f), ri(by - ty * rootW * 0.5f), ri(tipX), ri(tipY),
                 color);
}

float cyclePhase(uint32_t nowMs, uint32_t periodMs) {
  if (periodMs == 0) return 0.0f;
  return (nowMs % periodMs) / static_cast<float>(periodMs);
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
