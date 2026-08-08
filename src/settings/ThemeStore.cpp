#include "ThemeStore.h"

#include <Preferences.h>

namespace {
constexpr const char* kNamespace = "stackeye";
constexpr const char* kKeyTheme = "eyeTheme";
}  // namespace

namespace ThemeStore {

EyeTheme load() {
  Preferences p;
  if (!p.begin(kNamespace, /*readOnly=*/true)) return EyeTheme::STANDARD;
  const uint8_t v = p.getUChar(kKeyTheme, static_cast<uint8_t>(EyeTheme::STANDARD));
  p.end();
  if (v >= static_cast<uint8_t>(EyeTheme::COUNT)) return EyeTheme::STANDARD;
  return static_cast<EyeTheme>(v);
}

void save(EyeTheme t) {
  Preferences p;
  if (!p.begin(kNamespace, /*readOnly=*/false)) return;
  p.putUChar(kKeyTheme, static_cast<uint8_t>(t));
  p.end();
}

}  // namespace ThemeStore
