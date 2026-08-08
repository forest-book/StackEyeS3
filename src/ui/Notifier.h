#pragma once
#include <cstdint>

#include "EyeTheme.h"

// 発見演出(ピピッ!+2色フラッシュ)と選択音。非ブロッキング。
// I2C規約: M5.Speakerを触るのはUIタスク(Core1)のみ、という前提で使う。
class Notifier {
 public:
  // フラッシュ色をテーマに合わせる(点滅回数・周期は変わらない)
  void setTheme(EyeTheme t) { theme_ = t; }

  // S1の選択音「ピッ」(即時再生、fire-and-forget)
  void playSelectSound();

  // S3開始: 発見音1音目を即時再生し、フラッシュタイムラインを開始
  void startFoundEffect(uint32_t nowMs);

  // 毎ループ呼ぶ。演出中: trueを返し bgColorOut にテーマ別のフラッシュ2色を設定。
  // 非演出中: falseを返し bgColorOut は変更しない。
  // 演出が完了した直後の呼び出しで一度だけ justFinished() が true になる。
  bool update(uint32_t nowMs, uint16_t& bgColorOut);

  bool active() const;
  bool justFinished();  // 完了エッジを1回だけ返す(呼ぶとクリア)

 private:
  EyeTheme theme_ = EyeTheme::STANDARD;
  bool active_ = false;
  uint32_t startMs_ = 0;
  bool tone2Fired_ = false;
  bool justFinishedFlag_ = false;
};
