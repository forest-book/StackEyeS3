#include "GyaruEyeStyle.h"

#include <algorithm>
#include <cmath>

#include "../config.h"  // GYARU_* 配色

namespace {
constexpr float kPi = 3.14159265358979323846f;

// --- アイライン ---
// 白目より一回り大きい黒楕円をアイラインとし、その内側に「下へずらした」白目楕円を
// 重ねることで上ラインだけを極太にする。画面(320x240)に対して目がほぼ全画面なので、
// 外へ膨らませる描き方だと上下がはみ出すため、内側を削る構成にしている。
// 目そのものを一回り小さく描く。DEFAULTの目は画面(320x240)をほぼ埋めており、
// そのままだと外向きのつけまつげを描く余白が上下に10pxしか無い。中心(cx,cy)を
// 基準に瞳ごと等倍縮小するので、視線の方向・比率は変わらない。
constexpr float kEyeShrink = 0.86f;

constexpr float kLinerTopFrac    = 0.20f;   // 上ライン太さ(ry比)
constexpr float kLinerBottomFrac = 0.055f;  // 下ライン太さ(ry比)
constexpr float kLinerSideFrac   = 0.10f;   // 左右ライン太さ(rx比)

// --- 目尻の跳ね上げ(一つ目なので「目尻=画面右」に固定。GAZE_MIRROR_Xとは無関係) ---
// 各点は (rx比, ry比)。yは上が負。
constexpr float kWingRootA[2] = {0.86f, -0.50f};
constexpr float kWingRootB[2] = {0.99f, -0.08f};
constexpr float kWingTip[2]   = {1.34f, -0.80f};

// --- つけまつげ ---
// 目の上端は画面上端まで10px程度しかないため、真上(90度)付近は長さを詰める
// (kUpperLashTaperがsinθに比例して短くする)。
constexpr int   kUpperLashCount = 9;
constexpr float kUpperLashDeg0  = 14.0f;   // 目尻側(右)
constexpr float kUpperLashDeg1  = 166.0f;  // 目頭側(左)
constexpr float kUpperLashLen   = 32.0f;   // 基準長(px, scale=1)
constexpr float kUpperLashRootW = 10.0f;   // 根本の太さ(束感)
constexpr float kUpperLashTaper = 0.55f;
constexpr float kUpperLashTilt  = 0.35f;   // 先端を目尻側へ倒す量(len比)

constexpr int   kLowerLashCount = 6;
constexpr float kLowerLashDeg0  = 205.0f;
constexpr float kLowerLashDeg1  = 335.0f;
constexpr float kLowerLashLen   = 18.0f;
constexpr float kLowerLashRootW = 6.0f;
constexpr float kLowerLashTaper = 0.60f;
constexpr float kLowerLashTilt  = 0.15f;

// --- ラメアイシャドウ ---
constexpr float kShadowHeightFrac = 0.35f;  // 白目楕円の高さに対する帯の高さ
constexpr float kShadowFadeStart  = 0.75f;  // ここから下端にかけて白へ溶かす
constexpr float kGlitterTwinkleRate = 0.005f;  // rad/ms
constexpr float kGlitterOnThreshold = 0.25f;
constexpr float kGlitterInset       = 0.88f;   // 帯の縁に寄りすぎないよう内側へ

// ラメの位置(u: 半幅に対する-1..1, v: 帯高さに対する0..1)。毎フレーム乱数だと
// チカチカしすぎるので座標は固定し、明滅の位相だけを時間で動かす。
constexpr int kGlitterCount = 14;
constexpr float kGlitterUV[kGlitterCount][2] = {
    {-0.82f, 0.22f}, {-0.61f, 0.58f}, {-0.44f, 0.12f}, {-0.28f, 0.74f},
    {-0.12f, 0.34f}, {0.05f, 0.66f},  {0.19f, 0.18f},  {0.33f, 0.86f},
    {0.47f, 0.42f},  {0.62f, 0.09f},  {0.71f, 0.71f},  {0.86f, 0.30f},
    {-0.70f, 0.90f}, {0.55f, 0.60f},
};

int ri(float v) { return static_cast<int>(lroundf(v)); }

// 楕円(rx,ry)上の角度degの点(中心相対)と、その点の外向き単位法線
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

// 楕円の縁から外向きに1本描く。根本を太く先端を細くして束感を出す。
// lidY: まばたきで下がった上まぶたのy。根本がそれより上なら差分だけ下へ平行移動する
// (閉じるほどまつげが降りてきて、閉じた目にまつげが乗った絵になる)。
void drawLash(M5Canvas& c, int cx, int cy, float rx, float ry, float deg, float len,
              float rootW, float taper, float tilt, float lidY, uint16_t color) {
  float px, py, nx, ny;
  ellipsePointNormal(rx, ry, deg, px, py, nx, ny);

  const float sinAbs = fabsf(sinf(deg * kPi / 180.0f));
  const float l = len * (1.0f - taper * sinAbs);
  if (l <= 0.0f) return;

  float bx = cx + px;
  float by = cy + py;
  const float shift = std::max(0.0f, lidY - by);
  by += shift;

  const float tipX = bx + nx * l + tilt * l;
  const float tipY = by + ny * l;

  // 接線方向 = 法線の90度回転。根本の幅をこの方向に取る
  const float tx = -ny, ty = nx;
  c.fillTriangle(ri(bx + tx * rootW * 0.5f), ri(by + ty * rootW * 0.5f),
                 ri(bx - tx * rootW * 0.5f), ri(by - ty * rootW * 0.5f), ri(tipX), ri(tipY),
                 color);
}
}  // namespace

uint16_t GyaruEyeStyle::backdrop(uint16_t bgColor) const {
  // 発見フラッシュ中(bgColorが黒以外)はフラッシュ色を優先する
  return (bgColor == TFT_BLACK) ? GYARU_SKIN_COLOR : bgColor;
}

void GyaruEyeStyle::render(M5Canvas& c, const EyeFrame& src) const {
  // まつげの余白を作るため中心基準で等倍縮小したフレームを作り、以降はこれで描く
  EyeFrame f = src;
  f.rx = ri(src.rx * kEyeShrink);
  f.ry = ri(src.ry * kEyeShrink);
  f.pupilX = src.cx + ri((src.pupilX - src.cx) * kEyeShrink);
  f.pupilY = src.cy + ri((src.pupilY - src.cy) * kEyeShrink);
  f.pupilR = ri(src.pupilR * kEyeShrink);
  f.scale = src.scale * kEyeShrink;

  const float rxf = static_cast<float>(f.rx);
  const float ryf = static_cast<float>(f.ry);

  // 1) 目尻の跳ね上げ。アイライン楕円より先に描き、根本を楕円で覆って繋げる
  c.fillTriangle(ri(f.cx + kWingRootA[0] * rxf), ri(f.cy + kWingRootA[1] * ryf),
                 ri(f.cx + kWingRootB[0] * rxf), ri(f.cy + kWingRootB[1] * ryf),
                 ri(f.cx + kWingTip[0] * rxf), ri(f.cy + kWingTip[1] * ryf),
                 GYARU_LINER_COLOR);

  // 2) アイライン(目の外形) → 3) 白目(内側を下へずらして上ラインを太く)
  c.fillEllipse(f.cx, f.cy, f.rx, f.ry, GYARU_LINER_COLOR);

  const int linerTop    = ri(kLinerTopFrac * ryf);
  const int linerBottom = ri(kLinerBottomFrac * ryf);
  const int linerSide   = ri(kLinerSideFrac * rxf);
  const int inRx = f.rx - linerSide;
  const int inRy = (2 * f.ry - linerTop - linerBottom) / 2;
  const int inCy = f.cy - f.ry + linerTop + inRy;
  if (inRx <= 0 || inRy <= 0) return;
  c.fillEllipse(f.cx, inCy, inRx, inRy, TFT_WHITE);

  // 4) ラメアイシャドウの下地(白目の上端から高さの一定割合を青→マゼンタで塗る)
  const int bandTop = inCy - inRy;
  const int bandH = ri(kShadowHeightFrac * 2.0f * inRy);
  for (int y = bandTop; y < bandTop + bandH; ++y) {
    const int hw = ri(eyestyle::ellipseHalfWidth(static_cast<float>(inRx),
                                                 static_cast<float>(inRy),
                                                 static_cast<float>(y - inCy)));
    if (hw <= 0) continue;
    const float t = (bandH > 0) ? static_cast<float>(y - bandTop) / static_cast<float>(bandH) : 0.0f;
    uint16_t col = eyestyle::lerp565(GYARU_SHADOW_TOP, GYARU_SHADOW_BOTTOM, t);
    if (t > kShadowFadeStart) {
      // 下端は白目へ溶かして境界の線が出ないようにする
      col = eyestyle::lerp565(col, TFT_WHITE, (t - kShadowFadeStart) / (1.0f - kShadowFadeStart));
    }
    c.drawFastHLine(f.cx - hw, y, 2 * hw, col);
  }

  // 5) 瞳+ハイライト(DEFAULTと共通)
  eyestyle::drawPupil(c, f);

  // 6) ラメ。瞳の上にも乗るよう瞳の後に描く
  for (int i = 0; i < kGlitterCount; ++i) {
    const float twinkle = sinf(f.tMs * kGlitterTwinkleRate + i * 1.9f);
    if (twinkle < kGlitterOnThreshold) continue;
    const int gy = bandTop + ri(kGlitterUV[i][1] * bandH);
    const float hw = eyestyle::ellipseHalfWidth(static_cast<float>(inRx), static_cast<float>(inRy),
                                                static_cast<float>(gy - inCy));
    if (hw <= 1.0f) continue;
    const int gx = f.cx + ri(kGlitterUV[i][0] * hw * kGlitterInset);
    c.fillCircle(gx, gy, (i % 3 == 0) ? 2 : 1, GYARU_GLITTER_COLOR);
  }

  // 7) まぶた(DEFAULTと共通)
  eyestyle::drawUpperLid(c, f);
  eyestyle::drawLowerLid(c, f);

  // 8) つけまつげ。まぶたの後に描くので、閉じた目にもまつげが乗る。
  // 完全に閉じるとまぶたラインは楕円の下端まで来るが、そこまでまつげを
  // 引きずり下ろすと不自然なので中心(=閉じ目のまつげ位置)で止める。
  const float lidY = std::min(static_cast<float>(eyestyle::upperLidY(f)),
                              static_cast<float>(f.cy));
  const float step = (kUpperLashCount > 1)
                         ? (kUpperLashDeg1 - kUpperLashDeg0) / (kUpperLashCount - 1)
                         : 0.0f;
  for (int i = 0; i < kUpperLashCount; ++i) {
    drawLash(c, f.cx, f.cy, rxf, ryf, kUpperLashDeg0 + step * i, kUpperLashLen * f.scale,
             kUpperLashRootW * f.scale, kUpperLashTaper, kUpperLashTilt, lidY,
             GYARU_LINER_COLOR);
  }

  // 下まつげは下まぶた(S4のドヤ顔)の閉じ具合に比例して引っ込める。
  // 閉じた下まぶたからまつげが生えたままだと不自然なため。
  const float lidClose = (S4_LID_COVERAGE > 0.0f)
                             ? std::clamp(f.lowerLidCoverage / S4_LID_COVERAGE, 0.0f, 1.0f)
                             : 0.0f;
  const float lowerLashScale = 1.0f - lidClose;
  if (lowerLashScale <= 0.0f) return;

  const float lstep = (kLowerLashCount > 1)
                          ? (kLowerLashDeg1 - kLowerLashDeg0) / (kLowerLashCount - 1)
                          : 0.0f;
  for (int i = 0; i < kLowerLashCount; ++i) {
    // 下まつげの根本は常に楕円の縁(上まぶたの影響は受けない)
    drawLash(c, f.cx, f.cy, rxf, ryf, kLowerLashDeg0 + lstep * i,
             kLowerLashLen * f.scale * lowerLashScale,
             kLowerLashRootW * f.scale * lowerLashScale, kLowerLashTaper, kLowerLashTilt,
             -1.0e9f, GYARU_LINER_COLOR);
  }
}
