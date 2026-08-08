#include "TargetSelectUI.h"

namespace {
// ヘッダ("SELECT TARGET")のy座標(中央揃え)
constexpr int kHeaderY = 150;

// 品目ボタン(1個目)の矩形。2個目以降は縦にずらす(素朴な実装)。
constexpr int kButtonX = 40;
constexpr int kButtonY = 176;
constexpr int kButtonW = 240;
constexpr int kButtonH = 52;
constexpr int kButtonRadius = 12;
constexpr int kButtonSpacingY = 60;

struct ButtonRect {
  int x, y, w, h;
};

// draw()とhitTest()で同一の矩形定義を使うための共有ヘルパ
ButtonRect buttonRectForIndex(size_t i) {
  return ButtonRect{kButtonX, kButtonY - static_cast<int>(i) * kButtonSpacingY, kButtonW, kButtonH};
}
}  // namespace

void TargetSelectUI::setItems(const TargetItem* items, size_t count) {
  items_ = items;
  count_ = count;
}

void TargetSelectUI::draw(M5Canvas& canvas, uint32_t nowMs) {
  (void)nowMs;  // 将来のアニメ用。現時点では未使用。

  canvas.setTextDatum(textdatum_t::middle_center);

  canvas.setTextSize(2);
  canvas.setTextColor(TFT_LIGHTGREY);
  canvas.drawString("SELECT TARGET", canvas.width() / 2, kHeaderY);

  for (size_t i = 0; i < count_; ++i) {
    const ButtonRect r = buttonRectForIndex(i);
    canvas.fillRoundRect(r.x, r.y, r.w, r.h, kButtonRadius, TFT_ORANGE);
    canvas.setTextColor(TFT_BLACK);
    canvas.drawString(items_[i].name, r.x + r.w / 2, r.y + r.h / 2);
  }

  // 他の描画(fps表示等、setCursor+printfのカーソル基準描画)へdatumが
  // 漏れないよう、canvasの状態を既定値に戻す。
  canvas.setTextDatum(textdatum_t::top_left);
}

bool TargetSelectUI::hitTest(int x, int y, uint8_t& labelOut) const {
  for (size_t i = 0; i < count_; ++i) {
    const ButtonRect r = buttonRectForIndex(i);
    if (x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h) {
      labelOut = items_[i].labelId;
      return true;
    }
  }
  return false;
}
