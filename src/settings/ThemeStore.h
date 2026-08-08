#pragma once
#include "../ui/EyeTheme.h"

// ひとつ目テーマの永続化(NVS)。呼ぶのはCore1(loop/setup)のみ。
// NVSハンドルは持ち越さず、load/saveのたびにbegin/endする。
namespace ThemeStore {

// 未保存・範囲外・NVSオープン失敗のいずれでも EyeTheme::STANDARD を返す
EyeTheme load();
void save(EyeTheme t);

}  // namespace ThemeStore
