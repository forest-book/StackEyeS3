#pragma once
#include <cstdint>

// ひとつ目アイコンの見た目バリエーション。
// 描画の実体は src/ui/*EyeStyle.cpp、永続化は src/settings/ThemeStore。
// 値は NVS にそのまま保存するため、既存の割り当てを変えないこと。
// 既定値の名前が STANDARD なのは、Arduino.h が `#define DEFAULT 1`(analogReference用)
// を持っており DEFAULT という識別子が使えないため。
enum class EyeTheme : uint8_t {
  STANDARD = 0,  // MVP からの標準の目
  GYARU    = 1,  // 平成ギャル(極太アイライン+つけまつげ+ラメ)
  KAGUYA   = 2,  // かぐや姫(発見すると瞳の中でウサギが餅つきを始める)
  COUNT
};

// S1 のテーマボタン表示用。M5GFX の標準フォントに合わせて ASCII 固定。
inline const char* eyeThemeName(EyeTheme t) {
  switch (t) {
    case EyeTheme::GYARU:  return "GYARU";
    case EyeTheme::KAGUYA: return "KAGUYA";
    default:               return "NORMAL";
  }
}

inline EyeTheme nextEyeTheme(EyeTheme t) {
  return static_cast<EyeTheme>((static_cast<uint8_t>(t) + 1) %
                               static_cast<uint8_t>(EyeTheme::COUNT));
}
