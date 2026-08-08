#pragma once
#include <cstdint>

// 発見演出(ピピッ!+白黄フラッシュ)と選択音。非ブロッキング。
// I2C規約: M5.Speakerを触るのはUIタスク(Core1)のみ、という前提で使う。
class Notifier {
 public:
  // S1の選択音「ピッ」(即時再生、fire-and-forget)
  void playSelectSound();

  // S3開始: 発見音1音目を即時再生し、フラッシュタイムラインを開始
  void startFoundEffect(uint32_t nowMs);

  // 毎ループ呼ぶ。演出中: trueを返し bgColorOut にフラッシュ色(白/黄)を設定。
  // 非演出中: falseを返し bgColorOut は変更しない。
  // 演出が完了した直後の呼び出しで一度だけ justFinished() が true になる。
  bool update(uint32_t nowMs, uint16_t& bgColorOut);

  bool active() const;
  bool justFinished();  // 完了エッジを1回だけ返す(呼ぶとクリア)

 private:
  bool active_ = false;
  uint32_t startMs_ = 0;
  bool tone2Fired_ = false;
  bool justFinishedFlag_ = false;
};
