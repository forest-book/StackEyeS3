#include "TargetSelectUI.h"

#include <cstdio>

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

// 目のテーマ切替ボタン。画面下部は品目ボタンで埋まっているため右上に置く
// (左上はfpsオーバーレイが使っている)。S1では目も描かれるのでプレビューを兼ねる。
// 高さ28px = GYARUの目尻跳ね上げ(先端がy≈32)に被らない上限。
constexpr int kThemeBtnX = 206;
constexpr int kThemeBtnY = 4;
constexpr int kThemeBtnW = 110;
constexpr int kThemeBtnH = 28;
constexpr int kThemeBtnRadius = 8;

struct ButtonRect {
  int x, y, w, h;

  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};

// draw()とhitTest()で同一の矩形定義を使うための共有ヘルパ
ButtonRect buttonRectForIndex(size_t i) {
  return ButtonRect{kButtonX, kButtonY - static_cast<int>(i) * kButtonSpacingY, kButtonW, kButtonH};
}

ButtonRect themeButtonRect() {
  return ButtonRect{kThemeBtnX, kThemeBtnY, kThemeBtnW, kThemeBtnH};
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

  // テーマ切替ボタン(現在のテーマ名を出す。押すと次のテーマへ)
  {
    const ButtonRect r = themeButtonRect();
    canvas.fillRoundRect(r.x, r.y, r.w, r.h, kThemeBtnRadius, TFT_DARKGREY);
    canvas.setTextSize(1);
    canvas.setTextColor(TFT_WHITE);
    char buf[24];
    snprintf(buf, sizeof(buf), "EYE: %s", eyeThemeName(theme_));
    canvas.drawString(buf, r.x + r.w / 2, r.y + r.h / 2);
  }

  // 他の描画(fps表示等、setCursor+printfのカーソル基準描画)へdatum/サイズが
  // 漏れないよう、canvasの状態を既定値に戻す。
  canvas.setTextDatum(textdatum_t::top_left);
  canvas.setTextSize(2);
}

SelectHit TargetSelectUI::hitTest(int x, int y, uint8_t& labelOut) const {
  if (themeButtonRect().contains(x, y)) return SelectHit::THEME_TOGGLE;

  for (size_t i = 0; i < count_; ++i) {
    if (buttonRectForIndex(i).contains(x, y)) {
      labelOut = items_[i].labelId;
      return SelectHit::ITEM;
    }
  }
  return SelectHit::NONE;
}
