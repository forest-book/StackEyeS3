#pragma once
#include <M5Unified.h>

#include <cstdint>

#include "StateMachine.h"  // lib/stackeye_logic(State enum)

// 1フレーム分の「目の状態」。EyeFace がアニメ計算(まばたき・視線・スケール)の
// 結果として組み立て、IEyeStyle はこれだけを見て描画する。
// アニメ挙動をテーマ間で分岐させないための境界。
struct EyeFrame {
  int      cx, cy;            // 白目中心
  int      rx, ry;            // スケール適用後の白目半径
  int      pupilX, pupilY;    // 瞳中心(絶対座標)
  int      pupilR;
  float    scale;             // ハイライト等、px定数のスケーリング係数
  float    upperLidFrac;      // 0..1 まばたきの閉じ具合(0=全開)
  float    lowerLidCoverage;  // 0..1 下まぶたが楕円高さを覆う割合(S4のドヤ顔)
  uint16_t bgColor;           // まぶたの塗り色(=背景色。フラッシュ中は白/黄)
  State    state;
  uint32_t tMs;    // 状態開始からの経過ms。状態遷移でリセットされる → 演出のイージング用
  uint32_t nowMs;  // 絶対時刻(millis)。遷移で巻き戻らない → 餅つき等の周期アニメ用
};

// canvas への描画だけに責任を持つ。実装はシングルトンで持ち回るため状態を持たない。
class IEyeStyle {
 public:
  virtual ~IEyeStyle() = default;
  virtual void render(M5Canvas& c, const EyeFrame& f) const = 0;

  // 目の周りの地色。EyeFace はこの色で canvas を塗り、EyeFrame::bgColor
  // (=まぶたの塗り色)にも同じ色を入れる。既定は要求された背景色そのまま。
  // 発見フラッシュ中は bgColor がフラッシュ色になるので、それを上書きしないこと。
  virtual uint16_t backdrop(uint16_t bgColor) const { return bgColor; }
};

// スタイル間で共有する描画部品と幾何ヘルパ(EyeStyle.cpp)
namespace eyestyle {

void drawSclera(M5Canvas& c, const EyeFrame& f);    // 白目
void drawPupil(M5Canvas& c, const EyeFrame& f);     // 瞳+ハイライト2点
void drawUpperLid(M5Canvas& c, const EyeFrame& f);  // まばたきの上まぶた
void drawLowerLid(M5Canvas& c, const EyeFrame& f);  // S4の下まぶた(にっこり)

// 楕円中心から垂直距離 dy の位置における半幅。楕円外なら0。
float ellipseHalfWidth(float rx, float ry, float dy);
// 楕円(rx,ry)上の角度degの点(中心相対)と、その点の外向き単位法線
void ellipsePointNormal(float rx, float ry, float deg, float& px, float& py, float& nx, float& ny);
// 楕円の縁から外向きにまつげ1本。根本を太く先端を細くして束感を出す。
//   taper: sinθに比例して短くする度合い(画面上下の余白が狭いため)
//   tilt : 先端を目尻(+x)側へ倒す量(len比)
//   lidY : まばたきで下がった上まぶたのy。根本がそれより上なら差分だけ下へ平行移動する
//          (閉じるほどまつげが降りてきて、閉じた目にまつげが乗った絵になる)
void drawLash(M5Canvas& c, int cx, int cy, float rx, float ry, float deg, float len, float rootW,
              float taper, float tilt, float lidY, uint16_t color);
// RGB565の線形補間(t=0でa、t=1でb)
uint16_t lerp565(uint16_t a, uint16_t b, float t);
// nowMs から周期アニメの位相(0..1)を作る。floatに乗せる前に整数modを取るので、
// millisが大きくなっても位相の精度が落ちない
float cyclePhase(uint32_t nowMs, uint32_t periodMs);
// まばたきで下がった上まぶたのy座標(まつげの根本をここに合わせる)
int upperLidY(const EyeFrame& f);

}  // namespace eyestyle
