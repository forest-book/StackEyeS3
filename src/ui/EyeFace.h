#pragma once
#include <M5Unified.h>
#include "StateMachine.h"  // lib/stackeye_logic(State enum)
#include "EyeStyle.h"
#include "EyeTheme.h"

class EyeFace {
 public:
  // フルスクリーンcanvas(320x240, 16bit)をPSRAMに作成。失敗時false
  bool begin(M5GFX* display);
  // 見た目の切替。アニメ挙動(まばたき間隔・視線・S4の演出)は変わらない
  void setTheme(EyeTheme t);
  EyeTheme theme() const { return theme_; }
  // 状態変更通知(アニメ位相・まばたきタイマをリセット)
  void setState(State s, uint32_t nowMs);
  // 検出中心(0..1、入力画像座標系)。S3/S4の視線ターゲット
  void setGaze(float cx, float cy);
  // canvasに現フレームを描画(pushはしない)。bgColorは通常TFT_BLACK、フラッシュ中は白/黄
  void draw(uint32_t nowMs, uint16_t bgColor);
  // オーバーレイ描画用(S1のリスト等を上に重ねる)
  M5Canvas& canvas();
  // canvasを画面へ転送
  void push();

 private:
  // --- 幾何(仕様§5) ---
  static constexpr int kCenterX = 160;
  static constexpr int kCenterY = 120;
  static constexpr int kEyeRx = 100;
  static constexpr int kEyeRy = 110;
  static constexpr int kPupilR = 45;
  // ハイライトの位置・半径は見た目の値なので EyeStyle.cpp 側に置いた

  // 瞳の可動範囲(中心からのpx)
  static constexpr float kGazeRangeX = 55.0f;
  static constexpr float kGazeRangeY = 35.0f;

  // まばたき: 閉→開 計120ms(半分ずつ)
  static constexpr uint32_t kBlinkHalfMs = 60;
  // スケール遷移のイージング時間
  static constexpr uint32_t kScaleEaseMs = 150;
  // S3: 発見ターゲットへの急移動時間
  static constexpr uint32_t kS3GazeMoveMs = 150;
  // S4: 中央やや上へ戻るまでの時間("ゆっくり")
  static constexpr uint32_t kS4SettleMs = 500;
  // S4: 下まぶた(ドヤ顔)が閉じ切るまでの時間
  static constexpr uint32_t kS4LidEaseMs = 300;
  static constexpr float kS4LidCoverage = 0.25f;  // 楕円高さの1/4

  M5Canvas canvas_;
  M5GFX* display_ = nullptr;

  // 描画の委譲先。実体は EyeFace.cpp の静的シングルトン(動的確保なし)
  EyeTheme theme_ = EyeTheme::STANDARD;
  const IEyeStyle* style_ = nullptr;

  State state_ = State::S0_IDLE;
  uint32_t stateStartMs_ = 0;

  // 検出中心(0..1)
  float gazeCx_ = 0.5f;
  float gazeCy_ = 0.5f;

  // 状態遷移直前の瞳オフセット(S3/S4のlerp始点、遷移演出の連続性用)
  float srcOffsetX_ = 0.0f;
  float srcOffsetY_ = 0.0f;
  // 直近に描画した瞳オフセット・スケール(次の遷移のsrcとして使う)
  float lastOffsetX_ = 0.0f;
  float lastOffsetY_ = 0.0f;
  float scaleStart_ = 1.0f;
  float currentScale_ = 1.0f;

  // まばたき状態機械
  bool blinking_ = false;
  uint32_t blinkStartMs_ = 0;
  uint32_t nextBlinkMs_ = 0;

  void scheduleNextBlink(uint32_t nowMs);
  float updateBlinkUpperLid(uint32_t nowMs);
  float gazeOffsetX() const;
  float gazeOffsetY() const;
};
