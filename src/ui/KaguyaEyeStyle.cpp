#include "KaguyaEyeStyle.h"

#include <algorithm>
#include <cmath>

#include "../config.h"  // KAGUYA_* 配色 / S4_LID_COVERAGE

namespace {
constexpr float kPi = 3.14159265358979323846f;

// --- 目全体 ---
constexpr float kIrisRFrac   = 0.75f;  // 虹彩半径(白目rx比)。rx=100 で R=75
// 視線の減衰。虹彩R(0.75rx)+ 減衰後の振れ幅(0.45×55=25px)= 白目rx にちょうど内接する。
// EyeFace側の可動範囲は変えず、スタイル内のローカル変換で済ませている
constexpr float kGazeDamp     = 0.45f;
constexpr float kLidBandFrac  = 0.12f;  // 上まぶたの落ち影の高さ(白目の縦径比)
constexpr float kLidSolidFrac = 0.25f;  // そのうち濃い赤茶で塗る割合(残りは白目へ溶かす)

// --- 発見の立ち上がり ---
// S3で瞳が検出方向へ寄る kS3GazeMoveMs と同じ時定数にして演出を揃える
constexpr uint32_t kExciteRiseMs = 150;

// --- 光の箋(発見時) ---
constexpr int      kRayCount         = 12;
constexpr float    kRayHalfDeg       = 3.5f;
constexpr float    kRayLenFrac       = 1.5f;  // 虹彩R比(実際は白目の縁で切る)
constexpr uint32_t kRaySpinPeriodMs  = 5000;  // 箋1本ぶん回るまでの時間
constexpr uint32_t kRayPulsePeriodMs = 1600;
constexpr float    kRayEdgeInset     = 0.98f;  // 白目の縁より内側で止める

// --- 虹彩の階調 ---
constexpr int   kIrisSteps    = 5;
constexpr float kIrisCoreFrac = 0.18f;  // 最内円の半径(R比)
constexpr int   kMoonRingW    = 3;      // 満月リングの太さ

// --- ハイライト(R比) ---
constexpr float kHiBigDy = -0.50f, kHiBigRx = 0.46f, kHiBigRy = 0.13f;
constexpr float kHiDotDx = 0.10f, kHiDotDy = -0.68f, kHiDotR = 0.05f;

// --- 縦の紡錘形の瞳(R比)。発見時は細く尖って「見開いた」感を出す ---
constexpr float kPupilCalmHalfW = 0.13f, kPupilCalmHalfH = 0.42f;
constexpr float kPupilHotHalfW  = 0.07f, kPupilHotHalfH  = 0.50f;

// --- 餅つきの舞台。すべて虹彩中心を原点とした S(シーン寸法)比。yは下が正 ---
constexpr float kSceneBase   = 0.60f;  // excite=0 側のシーン倍率(発見でふくらむ)
constexpr float kMortarCy    = 0.40f;
constexpr float kMortarTopW  = 0.46f;  // 上面の全幅
constexpr float kMortarBotW  = 0.30f;
constexpr float kMortarH     = 0.28f;
constexpr float kMochiCy     = 0.24f;
constexpr float kMochiRx     = 0.17f;
constexpr float kMochiRy     = 0.075f;
constexpr float kMochiSquash = 0.35f;  // 着地時に潰れる量

constexpr float kRabbitBodyRx = 0.13f;
constexpr float kRabbitBodyRy = 0.17f;
constexpr float kRabbitHeadR  = 0.095f;
constexpr float kRabbitHeadDy = -0.21f;  // 体の中心から見た頭の位置
constexpr float kRabbitEarRx  = 0.032f;
constexpr float kRabbitEarRy  = 0.100f;
constexpr float kRabbitEarDx  = 0.055f;
constexpr float kRabbitEarDy  = -0.150f;

constexpr float kPounderCx = -0.44f, kPounderCy = 0.06f;  // 杵を振るウサギ(左)
constexpr float kTurnerCx  = 0.44f, kTurnerCy = 0.12f;    // 餅を返すウサギ(右)
constexpr float kRabbitLean = 0.05f;                       // 頭を内側へ寄せる量

constexpr float kPestleHeadRx = 0.10f, kPestleHeadRy = 0.07f;
constexpr float kPestleW      = 0.045f;
constexpr float kPestleLift   = 0.42f;  // 振り上げ量
constexpr float kPawDx = 0.13f, kPawDy = -0.10f;  // ウサギ中心から見た手の位置
constexpr float kGlowPx = 2.0f;                    // 発光ハローの太さ

// 餅つきの余韻に飛ぶ光の粒(餅の中心からの S 比オフセット)
constexpr int kSparkCount = 5;
constexpr float kSparkUV[kSparkCount][2] = {
    {-0.22f, -0.10f}, {-0.10f, -0.20f}, {0.02f, -0.24f}, {0.14f, -0.18f}, {0.24f, -0.07f},
};

// --- まつげ(参照画像どおり細く控えめ。目尻=画面右側にだけ生やす) ---
constexpr int   kUpperLashCount = 4;
constexpr float kUpperLashDeg0 = 8.0f, kUpperLashDeg1 = 56.0f;
constexpr float kUpperLashLen = 22.0f, kUpperLashRootW = 5.0f;
constexpr float kUpperLashTaper = 0.45f, kUpperLashTilt = 0.30f;

constexpr int   kLowerLashCount = 5;
constexpr float kLowerLashDeg0 = 300.0f, kLowerLashDeg1 = 348.0f;
constexpr float kLowerLashLen = 14.0f, kLowerLashRootW = 3.0f;
constexpr float kLowerLashTaper = 0.35f, kLowerLashTilt = 0.10f;

int ri(float v) { return static_cast<int>(lroundf(v)); }
float smoothstep(float t) { return t * t * (3.0f - 2.0f * t); }

// 発見の度合い。S0〜S2は0、S3で0→1に立ち上げ、S4は1で保持
// (S4に入るとtMsがリセットされるため、立ち上げ済みとして扱う)
float exciteFor(State s, uint32_t tMs) {
  switch (s) {
    case State::S3_FOUND:
      return smoothstep(std::clamp(tMs / static_cast<float>(kExciteRiseMs), 0.0f, 1.0f));
    case State::S4_HOLD:
      return 1.0f;
    default:
      return 0.0f;
  }
}

// 白目楕円の内側の点(ox,oy = 楕円中心からの相対)から方向(dx,dy)へ伸ばしたとき、
// 楕円の縁に当たるまでの距離。光の箋を白目からはみ出させないために使う
float distToEllipseEdge(float ox, float oy, float dx, float dy, float rx, float ry) {
  if (rx <= 0.0f || ry <= 0.0f) return 0.0f;
  const float irx2 = 1.0f / (rx * rx), iry2 = 1.0f / (ry * ry);
  const float a = dx * dx * irx2 + dy * dy * iry2;
  if (a <= 0.0f) return 0.0f;
  const float b = 2.0f * (ox * dx * irx2 + oy * dy * iry2);
  const float cc = ox * ox * irx2 + oy * oy * iry2 - 1.0f;
  const float disc = b * b - 4.0f * a * cc;
  if (disc <= 0.0f) return 0.0f;
  return (-b + sqrtf(disc)) / (2.0f * a);
}

// 太さのある線分(杵の柄)。三角形2枚で四角形を作る
void fillThickLine(M5Canvas& c, float x0, float y0, float x1, float y1, float w, uint16_t col) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float len = sqrtf(dx * dx + dy * dy);
  if (len <= 0.0f || w <= 0.0f) return;
  const float nx = -dy / len * w * 0.5f, ny = dx / len * w * 0.5f;
  c.fillTriangle(ri(x0 + nx), ri(y0 + ny), ri(x0 - nx), ri(y0 - ny), ri(x1 + nx), ri(y1 + ny),
                 col);
  c.fillTriangle(ri(x1 + nx), ri(y1 + ny), ri(x1 - nx), ri(y1 - ny), ri(x0 - nx), ri(y0 - ny),
                 col);
}

void fillEllipseSafe(M5Canvas& c, float x, float y, float rx, float ry, uint16_t col) {
  c.fillEllipse(ri(x), ri(y), std::max(1, ri(rx)), std::max(1, ri(ry)), col);
}

// 杵の振り(0=打ち下ろした状態、1=振り上げた状態)と、着地の余韻(0..1)
float pestleLift(uint32_t nowMs, float& impact) {
  const float t = eyestyle::cyclePhase(nowMs, KAGUYA_POUND_PERIOD_MS);
  impact = 0.0f;
  if (t < 0.55f) return smoothstep(t / 0.55f);  // 振り上げ(ゆっくり)
  if (t < 0.70f) {                              // 打ち下ろし(落ちるほど速い)
    const float u = (t - 0.55f) / 0.15f;
    return 1.0f - u * u;
  }
  impact = std::max(0.0f, 1.0f - (t - 0.70f) / 0.15f);  // 打った直後の余韻
  return 0.0f;
}

// ウサギ1匹を1パス描く。耳→頭→体の順(後に描いたものが根本を覆う)
void rabbitPass(M5Canvas& c, float ox, float oy, float S, float lean, float inflate,
                uint16_t col) {
  const float hx = ox + lean * S, hy = oy + kRabbitHeadDy * S;
  fillEllipseSafe(c, hx - kRabbitEarDx * S, hy + kRabbitEarDy * S, kRabbitEarRx * S + inflate,
                  kRabbitEarRy * S + inflate, col);
  fillEllipseSafe(c, hx + kRabbitEarDx * S, hy + kRabbitEarDy * S, kRabbitEarRx * S + inflate,
                  kRabbitEarRy * S + inflate, col);
  fillEllipseSafe(c, hx, hy, kRabbitHeadR * S + inflate, kRabbitHeadR * S + inflate, col);
  fillEllipseSafe(c, ox, oy, kRabbitBodyRx * S + inflate, kRabbitBodyRy * S + inflate, col);
}

// 餅つきの舞台(臼・餅・杵・ウサギ2匹)を1パス描く。
// inflate>0 + 淡ピンク で発光ハロー、inflate=0 + 白 で本体、の2回呼びで光らせる。
// 全パーツをパスごとにまとめて描くので、ハローが個々の輪郭を分断しない。
void mochiScenePass(M5Canvas& c, float ix, float iy, float S, float lift, float impact,
                    float inflate, uint16_t col) {
  // 臼(台形)
  const float mTop = iy + (kMortarCy - kMortarH * 0.5f) * S - inflate;
  const float mBot = iy + (kMortarCy + kMortarH * 0.5f) * S + inflate;
  const float tw = kMortarTopW * 0.5f * S + inflate;
  const float bw = kMortarBotW * 0.5f * S + inflate;
  c.fillTriangle(ri(ix - tw), ri(mTop), ri(ix + tw), ri(mTop), ri(ix + bw), ri(mBot), col);
  c.fillTriangle(ri(ix - tw), ri(mTop), ri(ix + bw), ri(mBot), ri(ix - bw), ri(mBot), col);

  // 餅(つかれた瞬間だけ横に潰れる)
  const float squash = 1.0f - kMochiSquash * impact;
  const float mochiRy = kMochiRy * S * squash;
  fillEllipseSafe(c, ix, iy + kMochiCy * S + (kMochiRy * S - mochiRy),
                  kMochiRx * S / squash + inflate, mochiRy + inflate, col);

  // 杵: 左のウサギの手から餅の上へ。打つ側(頭)が上下する
  const float headX = ix + 0.02f * S;
  const float headY =
      iy + (kMochiCy - kMochiRy - kPestleHeadRy) * S - lift * kPestleLift * S;
  const float pawX = ix + (kPounderCx + kPawDx) * S;
  const float pawY = iy + (kPounderCy + kPawDy) * S;
  fillThickLine(c, pawX, pawY, headX, headY, kPestleW * S + inflate * 2.0f, col);
  fillEllipseSafe(c, headX, headY, kPestleHeadRx * S + inflate, kPestleHeadRy * S + inflate, col);

  rabbitPass(c, ix + kPounderCx * S, iy + kPounderCy * S, S, kRabbitLean, inflate, col);
  rabbitPass(c, ix + kTurnerCx * S, iy + kTurnerCy * S, S, -kRabbitLean, inflate, col);
}

void drawRays(M5Canvas& c, const EyeFrame& f, float ix, float iy, float R, float excite) {
  const float step = 360.0f / kRayCount;
  const float spin = eyestyle::cyclePhase(f.nowMs, kRaySpinPeriodMs) * step;
  const float pulse =
      1.0f + 0.10f * sinf(eyestyle::cyclePhase(f.nowMs, kRayPulsePeriodMs) * 2.0f * kPi);
  const uint16_t col = eyestyle::lerp565(KAGUYA_SCLERA_COLOR, KAGUYA_FLASH_B, excite);
  const float desired = R * kRayLenFrac * pulse;
  const float ox = ix - f.cx, oy = iy - f.cy;
  const float rxf = static_cast<float>(f.rx), ryf = static_cast<float>(f.ry);

  for (int i = 0; i < kRayCount; ++i) {
    const float base = spin + i * step;
    float px[2], py[2];
    for (int e = 0; e < 2; ++e) {
      const float th = (base + (e == 0 ? -kRayHalfDeg : kRayHalfDeg)) * kPi / 180.0f;
      const float dx = cosf(th), dy = -sinf(th);
      const float lim = distToEllipseEdge(ox, oy, dx, dy, rxf, ryf) * kRayEdgeInset;
      const float len = std::min(desired, lim);
      px[e] = ix + dx * len;
      py[e] = iy + dy * len;
    }
    c.fillTriangle(ri(ix), ri(iy), ri(px[0]), ri(py[0]), ri(px[1]), ri(py[1]), col);
  }
}

// 中央が太く上下が尖った紡錘形。半幅は (1 - t²) で絞る
void drawSpindlePupil(M5Canvas& c, float cx, float cy, float halfW, float halfH, uint16_t col) {
  const int h = ri(halfH);
  if (h <= 0 || halfW <= 0.0f) return;
  for (int dy = -h; dy <= h; ++dy) {
    const float t = static_cast<float>(dy) / static_cast<float>(h);
    const int hw = ri(halfW * (1.0f - t * t));
    if (hw <= 0) continue;
    c.drawFastHLine(ri(cx) - hw, ri(cy) + dy, 2 * hw, col);
  }
}
}  // namespace

uint16_t KaguyaEyeStyle::backdrop(uint16_t bgColor) const {
  // 発見フラッシュ中(bgColorが黒以外)はフラッシュ色を優先する
  return (bgColor == TFT_BLACK) ? KAGUYA_SKIN_COLOR : bgColor;
}

void KaguyaEyeStyle::render(M5Canvas& c, const EyeFrame& f) const {
  const float rxf = static_cast<float>(f.rx);
  const float ryf = static_cast<float>(f.ry);
  const float excite = exciteFor(f.state, f.tMs);

  // 虹彩は瞳のオフセットを減衰させた位置へ。虹彩R+振れ幅が白目rxに内接する
  const float R = kIrisRFrac * rxf;
  const float ix = f.cx + (f.pupilX - f.cx) * kGazeDamp;
  const float iy = f.cy + (f.pupilY - f.cy) * kGazeDamp;

  // 1) 白目
  c.fillEllipse(f.cx, f.cy, f.rx, f.ry, KAGUYA_SCLERA_COLOR);

  // 2) 光の箋(発見時のみ。虹彩の下に描くので外へ溢れた部分だけが見える)
  if (excite > 0.05f) drawRays(c, f, ix, iy, R, excite);

  // 3) 虹彩(同心円の階調)。平時=淡クリーム、発見=マゼンタ発光へ補間
  const uint16_t irisEdge =
      eyestyle::lerp565(KAGUYA_IRIS_CALM_EDGE, KAGUYA_IRIS_HOT_EDGE, excite);
  const uint16_t irisCore =
      eyestyle::lerp565(KAGUYA_IRIS_CALM_CORE, KAGUYA_IRIS_HOT_CORE, excite);
  for (int k = 0; k < kIrisSteps; ++k) {
    const float t = (kIrisSteps > 1) ? static_cast<float>(k) / (kIrisSteps - 1) : 0.0f;
    const float r = R * (1.0f - t * (1.0f - kIrisCoreFrac));
    c.fillCircle(ri(ix), ri(iy), std::max(1, ri(r)), eyestyle::lerp565(irisEdge, irisCore, t));
  }

  // 4) 虹彩の縁。平時は赤茶の細い輪、発見時は満月の白いリングになる
  const uint16_t ring = eyestyle::lerp565(KAGUYA_LINE_COLOR, KAGUYA_MOON_COLOR, excite);
  for (int w = 0; w < kMoonRingW; ++w) c.drawCircle(ri(ix), ri(iy), ri(R) - w, ring);

  // 5) 餅つきの舞台(発見時のみ)。excite でふくらみながら現れる
  if (excite > 0.10f) {
    const float S = R * (kSceneBase + (1.0f - kSceneBase) * excite);
    float impact = 0.0f;
    const float lift = pestleLift(f.nowMs, impact);
    mochiScenePass(c, ix, iy, S, lift, impact, kGlowPx, KAGUYA_GLOW_COLOR);
    mochiScenePass(c, ix, iy, S, lift, impact, 0.0f, KAGUYA_MOON_COLOR);

    // 打った直後に餅から光の粒が跳ねる
    if (impact > 0.1f) {
      const float sy = iy + kMochiCy * S;
      for (int i = 0; i < kSparkCount; ++i) {
        c.fillCircle(ri(ix + kSparkUV[i][0] * S), ri(sy + kSparkUV[i][1] * S * impact),
                     std::max(1, ri(2.0f * impact)), KAGUYA_MOON_COLOR);
      }
    }
  }

  // 6) 縦の紡錘形の瞳(発見時は細く尖る)
  drawSpindlePupil(c, ix, iy,
                   R * (kPupilCalmHalfW + (kPupilHotHalfW - kPupilCalmHalfW) * excite),
                   R * (kPupilCalmHalfH + (kPupilHotHalfH - kPupilCalmHalfH) * excite),
                   KAGUYA_PUPIL_COLOR);

  // 7) ハイライト(上部の横長の反射と、その上の小さな点)
  fillEllipseSafe(c, ix, iy + kHiBigDy * R, kHiBigRx * R, kHiBigRy * R, KAGUYA_HILIGHT_COLOR);
  c.fillCircle(ri(ix + kHiDotDx * R), ri(iy + kHiDotDy * R), std::max(1, ri(kHiDotR * R)),
               KAGUYA_MOON_COLOR);

  // 8) 上まぶたの落ち影。白目の上端に赤茶の帯を置き、下端は白目へ溶かす
  const int bandTop = f.cy - f.ry;
  const int bandH = ri(kLidBandFrac * 2.0f * ryf);
  const int solidH = ri(bandH * kLidSolidFrac);
  for (int y = bandTop; y < bandTop + bandH; ++y) {
    const int hw = ri(eyestyle::ellipseHalfWidth(rxf, ryf, static_cast<float>(y - f.cy)));
    if (hw <= 0) continue;
    uint16_t col = KAGUYA_LINE_COLOR;
    if (y >= bandTop + solidH) {
      const float t = static_cast<float>(y - bandTop - solidH) / std::max(1, bandH - solidH);
      col = eyestyle::lerp565(KAGUYA_LINE_COLOR, KAGUYA_SCLERA_COLOR, t);
    }
    c.drawFastHLine(f.cx - hw, y, 2 * hw, col);
  }

  // 9) まぶた(共通ヘルパ)
  eyestyle::drawUpperLid(c, f);
  eyestyle::drawLowerLid(c, f);

  // 10) まつげ。まぶたの後に描くので、閉じた目にもまつげが乗る
  const float lidY =
      std::min(static_cast<float>(eyestyle::upperLidY(f)), static_cast<float>(f.cy));
  const float ustep = (kUpperLashCount > 1)
                          ? (kUpperLashDeg1 - kUpperLashDeg0) / (kUpperLashCount - 1)
                          : 0.0f;
  for (int i = 0; i < kUpperLashCount; ++i) {
    eyestyle::drawLash(c, f.cx, f.cy, rxf, ryf, kUpperLashDeg0 + ustep * i,
                       kUpperLashLen * f.scale, kUpperLashRootW * f.scale, kUpperLashTaper,
                       kUpperLashTilt, lidY, KAGUYA_LINE_COLOR);
  }

  // 下まつげはS4で下まぶたが閉じるぶんだけ引っ込める(GYARUと同じ理由)
  const float lidClose = (S4_LID_COVERAGE > 0.0f)
                             ? std::clamp(f.lowerLidCoverage / S4_LID_COVERAGE, 0.0f, 1.0f)
                             : 0.0f;
  const float lowerScale = 1.0f - lidClose;
  if (lowerScale <= 0.0f) return;

  const float lstep = (kLowerLashCount > 1)
                          ? (kLowerLashDeg1 - kLowerLashDeg0) / (kLowerLashCount - 1)
                          : 0.0f;
  for (int i = 0; i < kLowerLashCount; ++i) {
    eyestyle::drawLash(c, f.cx, f.cy, rxf, ryf, kLowerLashDeg0 + lstep * i,
                       kLowerLashLen * f.scale * lowerScale,
                       kLowerLashRootW * f.scale * lowerScale, kLowerLashTaper, kLowerLashTilt,
                       -1.0e9f, KAGUYA_LINE_COLOR);
  }
}
