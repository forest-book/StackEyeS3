#include "Notifier.h"

#include <M5Unified.h>

#include "../config.h"

void Notifier::playSelectSound() {
  M5.Speaker.tone(SELECT_TONE_HZ, SELECT_TONE_MS);
}

void Notifier::startFoundEffect(uint32_t nowMs) {
  M5.Speaker.tone(FOUND_TONE1_HZ, FOUND_TONE1_MS);
  active_ = true;
  startMs_ = nowMs;
  tone2Fired_ = false;
  justFinishedFlag_ = false;
}

bool Notifier::update(uint32_t nowMs, uint16_t& bgColorOut) {
  if (!active_) return false;

  uint32_t elapsed = nowMs - startMs_;

  // 2音目: 1音目の再生時間が経過した時点で一度だけ再生
  if (!tone2Fired_ && elapsed >= FOUND_TONE1_MS) {
    M5.Speaker.tone(FOUND_TONE2_HZ, FOUND_TONE2_MS);
    tone2Fired_ = true;
  }

  if (elapsed >= S3_DURATION_MS) {
    // 演出終了。音の再再生はしない(1回のみ)。この呼び出し自体は非演出中として返す。
    active_ = false;
    justFinishedFlag_ = true;
    return false;
  }

  // フラッシュ: 1サイクル = S3_DURATION_MS / FLASH_COUNT(=400ms)。前半=A色、後半=B色。
  // 色はテーマ別(DEFAULT: 白⇔黄 / GYARU: マゼンタ⇔シアン)、周期は共通。
  constexpr uint32_t kCycleMs = S3_DURATION_MS / FLASH_COUNT;
  const bool gyaru = (theme_ == EyeTheme::GYARU);
  uint32_t phase = elapsed % kCycleMs;
  if (phase < kCycleMs / 2) {
    bgColorOut = gyaru ? GYARU_FLASH_A : DEFAULT_FLASH_A;
  } else {
    bgColorOut = gyaru ? GYARU_FLASH_B : DEFAULT_FLASH_B;
  }
  return true;
}

bool Notifier::active() const { return active_; }

bool Notifier::justFinished() {
  bool f = justFinishedFlag_;
  justFinishedFlag_ = false;
  return f;
}
