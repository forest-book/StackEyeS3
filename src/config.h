#pragma once
#include <cstdint>

// 検出(仕様§4。DETECT_FRAMESはM3実測により3→2に緩和:
// 3連続では信頼度の揺らぎでリセットされ6/10試行が発見1秒超え。
// 2連続で理論最小遅延294ms。誤報への影響は実測上軽微 — 仕様§11の想定どおり実測後見直し)
constexpr float    DETECT_THRESHOLD    = 0.80f;
constexpr uint8_t  DETECT_FRAMES       = 2;
constexpr uint32_t DETECT_GAP_RESET_MS = 400;

// 計測時のみtrue: Core0推論タスクの毎フレームei:ログ(受け入れ計測のレイテンシ解析用)。
// 常時有効だとCore1のログと混線し、ホストがCDCを読まない場合に推論が詰まるためデフォルト無効
constexpr bool VERBOSE_DETECT_LOG = false;

// 音(仕様§6)
constexpr uint16_t FOUND_TONE1_HZ = 2000;
constexpr uint16_t FOUND_TONE1_MS = 80;
constexpr uint16_t FOUND_TONE2_HZ = 2700;
constexpr uint16_t FOUND_TONE2_MS = 120;
constexpr uint16_t SELECT_TONE_HZ = 1500;
constexpr uint16_t SELECT_TONE_MS = 50;

// 発見演出(仕様§5+計画で定義)
constexpr uint8_t  FLASH_COUNT    = 3;
constexpr uint32_t S3_DURATION_MS = 1200;

// 入力・電源(計画で定義/仕様§9)
constexpr uint32_t LONG_PRESS_MS = 800;
constexpr uint32_t IDLE_DIM_MS   = 3UL * 60UL * 1000UL;

// 視線演出(M3実機キャリブレーション済み: 画面を返して見たとき
// 実際の物の方向と一致するようX反転が必要と実機確認)
constexpr bool GAZE_MIRROR_X = true;

// 検出器切替(M2到達: 実推論のEIDetectorへ切替済み。DummyDetectorはビルド上は温存)
constexpr bool USE_DUMMY_DETECTOR = false;
