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

// S4のドヤ顔笑い目: 下まぶたが楕円高さのどれだけを覆うか。
// GyaruEyeStyleが「下まつげをどれだけ引っ込めるか」の正規化にも使う
constexpr float S4_LID_COVERAGE = 0.25f;

// 発見フラッシュの2色(EyeThemeごと。点滅回数・周期は上のFLASH_COUNT/S3_DURATION_MS共通)
constexpr uint16_t DEFAULT_FLASH_A = 0xFFFF;  // 白
constexpr uint16_t DEFAULT_FLASH_B = 0xFFE0;  // 黄
constexpr uint16_t GYARU_FLASH_A   = 0xF81F;  // マゼンタ
constexpr uint16_t GYARU_FLASH_B   = 0x07FF;  // シアン
constexpr uint16_t KAGUYA_FLASH_A  = 0xFFFF;  // 白
constexpr uint16_t KAGUYA_FLASH_B  = 0xFF97;  // 淡金(月光)

// ギャルテーマ配色(形状のpx寸法はGyaruEyeStyle.cpp側。EyeFace.hが幾何を
// クラス内constexprで持つ既存の線引きに合わせている)
// 黒背景だと黒のアイライン/つけまつげが背景に溶けて見えないため、GYARUのときだけ
// 背景を日焼け肌色に置き換える(まぶたの塗り色も同じになるので閉じ目も自然になる)。
// 発見フラッシュ中はフラッシュ色が優先される。
constexpr uint16_t GYARU_SKIN_COLOR    = 0xCC4A;  // 日焼け肌(ガングロ)
constexpr uint16_t GYARU_LINER_COLOR   = 0x0000;  // 極太アイライン(黒)
constexpr uint16_t GYARU_SHADOW_TOP    = 0x001F;  // アイシャドウ上端(青)
constexpr uint16_t GYARU_SHADOW_BOTTOM = 0xF81F;  // アイシャドウ下端(マゼンタ)
constexpr uint16_t GYARU_GLITTER_COLOR = 0xFFFF;  // ラメ(白)

// かぐや姫テーマ配色。平時は淡いクリームの虹彩、発見(S3/S4)でマゼンタに発光し
// 瞳の中でウサギが餅をつき始める。GYARUと同じ理由で地色は肌色に置き換える
// (黒だと赤茶のまぶたライン・まつげが見えない)
constexpr uint16_t KAGUYA_SKIN_COLOR      = 0xFF1B;  // 淡い肌色(地色・まぶた)
constexpr uint16_t KAGUYA_SCLERA_COLOR    = 0xFFDF;  // 白目(ほぼ白)
constexpr uint16_t KAGUYA_LINE_COLOR      = 0xB166;  // まぶたライン・まつげ(赤茶)
constexpr uint16_t KAGUYA_IRIS_CALM_EDGE  = 0xF657;  // 平時 虹彩外周(淡ピンクベージュ)
constexpr uint16_t KAGUYA_IRIS_CALM_CORE  = 0xFFDC;  // 平時 虹彩中心(クリーム)
constexpr uint16_t KAGUYA_IRIS_HOT_EDGE   = 0xC94D;  // 発見 虹彩外周(濃マゼンタ)
constexpr uint16_t KAGUYA_IRIS_HOT_CORE   = 0xFCB9;  // 発見 虹彩中心(明ピンク)
constexpr uint16_t KAGUYA_MOON_COLOR      = 0xFFFF;  // 満月リング・光の箋・ウサギ本体
constexpr uint16_t KAGUYA_GLOW_COLOR      = 0xFE5C;  // 発光ハロー(淡ピンク)
constexpr uint16_t KAGUYA_PUPIL_COLOR     = 0x58C4;  // 縦の紡錘形の瞳(暗赤茶)
constexpr uint16_t KAGUYA_HILIGHT_COLOR   = 0xFF9F;  // 虹彩上部のハイライト
constexpr uint32_t KAGUYA_POUND_PERIOD_MS = 600;     // 餅つき1周期

// 入力・電源(計画で定義/仕様§9)
constexpr uint32_t LONG_PRESS_MS = 800;
constexpr uint32_t IDLE_DIM_MS   = 3UL * 60UL * 1000UL;

// 視線演出(M3実機キャリブレーション済み: 画面を返して見たとき
// 実際の物の方向と一致するようX反転が必要と実機確認)
constexpr bool GAZE_MIRROR_X = true;

// 検出器切替(M2到達: 実推論のEIDetectorへ切替済み。DummyDetectorはビルド上は温存)
constexpr bool USE_DUMMY_DETECTOR = false;
