# StackEye MVP 実装計画(M0〜M3 詳細 + M4 概要)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

## Context

`docs/StackEye_MVP仕様書_v0.2.md` に基づき、M5Stack CoreS3 単体で「探し物(品目1: M5StickC Plus)」をカメラ+Edge Impulse FOMOで検出し、音・画面フラッシュ・「ひとつ目」の表情で知らせるデバイスを作る。リポジトリは PlatformIO 初期テンプレート状態(雛形 `main.cpp` のみ)からのグリーンフィールド開発。最大の技術リスク(GC0308カメラのArduino対応・M5UnifiedとのI2C共存)は事前検証で解決策を確認済みで、M0で実機実証する。

**Goal:** 仕様書 v0.2 の M0〜M3 を完了し、「かざす→発見音→画面を返すとドヤ顔」の基本体験を一気通貫で動かす(MVPは品目1のみで成立、仕様§11)。

**Architecture:** 認識・状態機械・UI描画の3層分離。推論はCore0のFreeRTOSタスク、UI/状態機械/タッチはCore1のArduino loopTaskに分離し、検知結果を深さ1キュー(`xQueueOverwrite`)で受け渡す。認識部は `IDetector`(非ブロッキングpollモデル)で抽象化し、M1はダミー実装→M2でEI実装に差し替え(将来のUnitV2 UART JSONにも差し替え可能、仕様§10)。ハード非依存ロジック(状態機械・デバウンス)は `lib/stackeye_logic/` に置きArduino API禁止とし、Unityテストで駆動する。

**Tech Stack:** PlatformIO Core 6.1.19 / **pioarduino版 platform-espressif32 55.03.311**(Arduino 3.3.11 + IDF 5.5.5、esp32-camera GC0308完全対応)/ M5Unified 0.2.19 + M5GFX / Edge Impulse FOMO (MobileNetV2 0.35, 96×96, int8) Arduinoライブラリエクスポート。フォールバックとして公式 espressif32@6.12.0 の legacy env も用意。

## ユーザー決定事項(2026-08-08 確認済み)

- スコープ: **M0〜M3を詳細計画、M4は概要のみ**
- データ収集: **CoreS3 + microSD保存方式**(収集用ファームを本計画に含める。仕様§7の理想形)
- ひとつ目デザイン: **かわいい系**(白目+大きな黒瞳+ハイライト)

## Global Constraints(仕様書からの全体制約)

- 入力: 96×96。カメラはQVGA(320×240) RGB565で取得し中央クロップ+縮小(§4)
- 確定条件: 信頼度 **0.80以上かつ3フレーム連続**で発見確定(§4)
- 発見音: 「ピピッ!」2音上昇(2kHz 80ms → 2.7kHz 120ms)を**1回のみ**(§6)。音量は最大付近デフォルト(§6)
- 画面フラッシュ: 白⇔黄を3回点滅(§5)
- 探索中(S2)は無音・カメラプレビュー非表示(§5,§6)
- アニメは推論でブロックされず毎ループ更新、目標15fps以上(§5)
- 認識部は検知結果(ラベル・信頼度・中心座標)を返すモジュールとして分離(§10)
- デモはUSB-C給電基本。バッテリー時はS0待機3分で輝度低下(§9)
- 性能目標(仮、§8): 保証域30〜60cmで視野進入から1秒以内に発見音 / 誤報≦1回/分 / 検出率8/10以上 / 30分連続稼働

---

## 仕様書へのフィードバック(実装観点の不明点・不備)

### 不備(仕様書 v0.3 への追記推奨)

1. **S3の持続時間が未定義**: 「自動→S4」の遷移タイミング記述なし。→ 本計画では「発見音+フラッシュ3回の演出完了(約1.2秒)でS4へ」と定義。
2. **デバウンス中の中心座標の扱いが未定義**: 3フレームの座標はブレる。→ 「3フレームの中心座標の平均」を視線方向に使用。
3. **視線方向の左右反転(鏡像)問題**: カメラは背面向きのため、カメラ座標のXをそのまま瞳に使うと画面を返して見たとき左右が逆に感じる可能性。→ `GAZE_MIRROR_X` フラグで切替可能にし、M3で実機キャリブレーション。
4. **推論とUIの並行構成が未定義**: 「推論と描画は分離」(§5)の具体構成なし。→ Core0推論タスク+Core1 UIタスク+深さ1キューで実装。
5. **M5UnifiedとカメラのI2Cバス共有問題の記述なし**: GC0308のSCCBはCoreS3内部I2C(G12/G11、AXP2101・タッチ・AW88298等と同居)を共有する。→ M5Stack公式実装と同じ `M5.In_I2C.release()` 方式で解決(検証済み、下記)。M0の主目的がこのリスク潰し。
6. **複数品目時のモデル構成が暗黙的**: ターゲット選択は「1つのマルチクラスFOMOモデルからラベルを選ぶ」構成と解釈(品目追加=再学習)。M4で明記が必要。
7. **受け入れ基準(§8)の計測方法が未定義**: → 検出イベント(タイムスタンプ・ラベル・信頼度・推論時間)のシリアルログ計測モードをM3に含める。
8. **SDカードとLCDのSPIバス共有**(データ収集ファームに影響): CoreS3はSDとLCDが同一SPIバスで、LCDのD/CピンがSD MISO(G35)と同一。→ SDアクセスとLCD描画を並行させない設計にする。

### 明確化した解釈

- S1はMVPでは品目1の1択リスト(複数品目UIの骨格だけ用意)。S0→S1は任意タッチ。S4→S1の長押しは800ms。
- 音色(§11未決)は `config.h` の定数変更で実機聴き比べ調整可能にする。

---

## 技術検証で確定した事項(2026-08-08 調査済み・情報源は末尾)

1. **カメラは動く(公式実証パターンあり)**: M5Stack公式 `M5CoreS3` ライブラリの `GC0308.cpp` と同じ手順 = `M5.begin()` → **`M5.In_I2C.release()`** → `esp_camera_init()`。release後もM5Unifiedはトランザクション毎にバスを再取得するためタッチ・電源・スピーカーは動き続ける(GOB52氏のCameraWebServerで実証済み)。
2. **カメラ電源は `M5.begin()` が自動でON**(AXP2101 ALDO3=3.3V→カメラ、ALDO4=3.3V→TFカード)。**初期化順序「M5.begin → esp_camera_init」が必須**。
3. **CoreS3のXCLKは結線なし**(`pin_xclk = -1`、基板側でクロック供給)。ピン定義は下記コード参照。
4. **I2C競合の運用規約**: SCCB通信は `esp_camera_init()` と `sensor->set_*()` のみで発生し、`esp_camera_fb_get()` はI2C不使用。→ **カメラinitとset_*はUIタスクからのみ呼ぶ**規約にすれば推論タスクとのI2C競合は構造的に起きない。
5. **PSRAMはQSPI 8MB(Octalではない)**: `board_build.arduino.memory_type = qio_opi` を指定するとPSRAM初期化に失敗する。**指定しない**(デフォルト qio_qspi が正)。
6. **EIのESP-NN最適化は自動有効**: EI SDKがESP32-S3を検出して `EI_CLASSIFIER_TFLITE_ENABLE_ESP_NN(_S3)` を自動定義。build_flags指定は不要。S3 SIMDカーネル起因の誤動作報告があるため、異常時は `-DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN_S3=0` で切り分け。**int8量子化でデプロイすること**がS3アセンブリ最適化の条件。
7. **tensor arena(FOMO 96×96で約240〜250KB)は自動でPSRAMに載る**(EIの `ei_malloc` → `heap_caps_aligned_alloc`、arduino-esp32は16KB超をPSRAMへ)。仕様の想定7fps(115〜143ms)はこの構成の実測例と整合。まずデフォルトで実測。
8. **esp32-cameraのRGB565出力はビッグエンディアン**: 変換時に `__builtin_bswap16` が必須(忘れると色が壊れ精度が出ない)。LCDプレビュー時は `setSwapBytes(true)`。
9. **全画面16bitスプライト(150KB, PSRAM)のpushSpriteは約32ms** → 描画込み実効20〜25fpsで**目標15fpsはクリア可能**。不足時は8bitパレットスプライト(76.8KB、内部RAM)に切替。
10. **grab_mode は `CAMERA_GRAB_LATEST`**(推論が~140ms/回と遅いため常に最新フレームを取る。古いフレームだと視線演出がズレる)。fbは96×96変換後すぐ `esp_camera_fb_return()` し、推論中に保持しない。
11. **nativeテストはWindowsではMSYS2のGCC導入が必要**(現環境は未導入)。→ デフォルトは**実機上Unityテスト(`pio test -e cores3`)**とし、native envはオプションとして用意。

---

## ファイル構成

```
platformio.ini            — env:cores3(本体)/ env:cores3-collect(収集)/ env:cores3-legacy(予備)/ env:native(任意)
lib/
  stackeye_logic/         — ★ハード非依存純ロジック(Arduino.h禁止、テスト対象)
    DetectionTypes.h      —   Detection構造体
    StateMachine.{h,cpp}  —   S0〜S4状態機械
    DetectionFilter.{h,cpp} — 0.80×3フレームデバウンス+座標平均
  stackeye_inferencing/   — M2でEdge Impulseエクスポートzipを展開して配置
src/
  main.cpp                — M5.begin → CameraInit → 検知タスク起動 → UIループ
  config.h                — しきい値・タイミング・音・GAZE_MIRROR_X等の全定数
  detect/
    IDetector.h           — 抽象IF(非ブロッキングpoll)
    DummyDetector.{h,cpp} — M1用: タイマー+乱数で擬似検出
    EIDetector.{h,cpp}    — M2: Core0推論タスク内包
  camera/
    Camera.{h,cpp}        — esp_camera初期化(In_I2C.release方式)+96×96 RGB888変換(収集ファームと共有)
  ui/
    EyeFace.{h,cpp}       — ひとつ目スプライト描画(かわいい系、状態別アニメ)
    Notifier.{h,cpp}      — 発見音・選択音・白黄フラッシュ
    TargetSelectUI.{h,cpp}— S1選択画面
  collect/
    main_collect.cpp      — データ収集ファーム(タッチ撮影→240×240クロップ→JPEG→SD)
test/test_logic/
  test_state_machine.cpp
  test_detection_filter.cpp
docs/StackEye_MVP仕様書_v0.2.md — 既存(参照)
docs/superpowers/plans/2026-08-08-stackeye-mvp.md — 本計画のコピー(Task 0-0で保存)
```

**テスト方針**: `lib/stackeye_logic/` はArduino API非依存(時刻は `uint32_t nowMs` を引数注入)。Unityテストは実機実行(`pio test -e cores3`、test_build_srcはデフォルトfalseなのでsrc/のsetup/loopと衝突しない。ロジックはLDF経由でリンク)。テストは `#ifdef ARDUINO` で setup()/loop() と int main() を切り替える定石形にし、MSYS2 GCC導入時は `pio test -e native` でも同じテストが走る。

## 主要インターフェース定義

```cpp
// lib/stackeye_logic/DetectionTypes.h
#include <cstdint>
struct Detection {
    bool     found = false;
    uint8_t  labelId = 0;      // 0 = 品目1: M5StickC Plus
    float    confidence = 0.f; // 0.0〜1.0
    float    cx = 0.5f, cy = 0.5f; // 中心座標(入力画像座標系で0.0〜1.0に正規化)
    uint32_t timestampMs = 0;
};
```

```cpp
// src/detect/IDetector.h — 仕様§10「差し替え可能なインターフェース」
class IDetector {
public:
    virtual ~IDetector() = default;
    virtual bool begin() = 0;
    // 非ブロッキング。新しい推論結果があればtrueを返しoutに格納(EI実装は内部のCore0タスクがキューに書く)
    virtual bool poll(Detection& out) = 0;
};
```

```cpp
// lib/stackeye_logic/DetectionFilter.h
class DetectionFilter {
public:
    DetectionFilter(float threshold, uint8_t requiredFrames, uint32_t gapResetMs); // 0.80f, 3, 400
    // 推論1フレームごとに呼ぶ。確定した瞬間だけtrue(confirmedOutの座標は3フレーム平均)
    bool update(const Detection& d, uint8_t targetLabelId, Detection& confirmedOut);
    void reset();
};
```

```cpp
// lib/stackeye_logic/StateMachine.h
enum class State : uint8_t { S0_IDLE, S1_SELECT, S2_SEARCH, S3_FOUND, S4_HOLD };
enum class Event : uint8_t { TOUCH, LONG_PRESS, ITEM_SELECTED, DETECTION_CONFIRMED, FOUND_ANIM_DONE, TICK_3MIN_IDLE };
enum class Action : uint8_t { NONE, PLAY_SELECT_SOUND, START_FOUND_EFFECT, DIM_SCREEN, RESET_FILTER };
class StateMachine {
public:
    State state() const;
    Action handleEvent(Event e);  // 遷移して実行すべきアクションを返す(ハード操作は呼び出し側)
};
```

## 状態機械設計(仕様§3準拠)

```
S0_IDLE(まばたき) --TOUCH--> S1_SELECT(選択肢見回す)
S1_SELECT --ITEM_SELECTED--> S2_SEARCH(キョロキョロ・無音)[Action: PLAY_SELECT_SOUND, RESET_FILTER]
S2_SEARCH --DETECTION_CONFIRMED--> S3_FOUND [Action: START_FOUND_EFFECT(ピピッ!+フラッシュ3回+視線)]
S3_FOUND --FOUND_ANIM_DONE(1.2s)--> S4_HOLD(ドヤ顔保持・無音)
S4_HOLD --TOUCH--> S2_SEARCH [Action: RESET_FILTER] / --LONG_PRESS(800ms)--> S1_SELECT
S0_IDLE --TICK_3MIN_IDLE--> (状態維持)[Action: DIM_SCREEN](§9バッテリー時)
```

## 検出データフロー

```
[Core0] 推論タスク(EIDetector内部): esp_camera_fb_get(QVGA RGB565, GRAB_LATEST)
  → 中央240×240クロップ+96×96縮小+バイトスワップ+RGB888化 → fb_return
  → run_classifier → 最高信頼度のFOMO boxを Detection{label, conf, cx, cy} に
  → xQueueOverwrite(深さ1キュー)
[Core1] UIループ(loopTask): M5.update() → detector->poll()
  → DetectionFilter.update(0.80×3連続+座標平均) → 確定時 StateMachine(DETECTION_CONFIRMED)
  → EyeFace.render(nowMs, state, gazeXY)(毎ループ、15fps以上) + Notifier
I2C規約: カメラinit・sensor->set_*・M5.Speaker・タッチはすべてCore1のみ。Core0はfb取得と推論だけ。
```

## config.h の主要定数

```cpp
constexpr float    DETECT_THRESHOLD   = 0.80f;   // §4
constexpr uint8_t  DETECT_FRAMES      = 3;       // §4 デバウンス
constexpr uint32_t DETECT_GAP_RESET_MS = 400;    // 連続判定のフレーム間隔上限(~7fps×2フレーム分)
constexpr uint16_t FOUND_TONE1_HZ = 2000; constexpr uint16_t FOUND_TONE1_MS = 80;   // §6
constexpr uint16_t FOUND_TONE2_HZ = 2700; constexpr uint16_t FOUND_TONE2_MS = 120;  // §6
constexpr uint8_t  FLASH_COUNT   = 3;            // §5 白⇔黄
constexpr uint32_t S3_DURATION_MS = 1200;        // 演出完了→S4(本計画で定義)
constexpr uint32_t LONG_PRESS_MS  = 800;         // S4→S1
constexpr uint32_t IDLE_DIM_MS    = 3 * 60 * 1000; // §9
constexpr bool     GAZE_MIRROR_X  = false;       // M3実機キャリブレーションで決定
constexpr bool     USE_DUMMY_DETECTOR = true;    // M2でfalseに(EIDetector切替)
```

## ひとつ目アイコン仕様(かわいい系・確定)

- 構成: 白目(縦長楕円、中央、約200×220px)+黒瞳(r≈45px)+白ハイライト2つ+まぶた(上から被さる帯)
- S0: 3〜5秒ランダム間隔まばたき(120msで閉→開)、瞳は中央で微動 / S1: 瞳が画面下部の選択リストを見る
- S2: 瞳が左右キョロキョロ(サイン波、周期約1.6s+ランダム) / S3: 瞳が検出方向へ急移動+見開き(1.15倍)+白⇔黄フラッシュ
- S4: 見開き+瞳を中央やや上+下まぶたを1/4被せた笑い目=ドヤ顔
- 実装: `M5Canvas`(PSRAM、320×240×16bit)ダブルバッファ。視線: `pupilX = cx0 + (cx-0.5)*GAZE_RANGE*(GAZE_MIRROR_X?-1:1)`、GAZE_RANGE≈55px
- fps15未達時のフォールバック: 8bitパレットスプライト(内部RAM+DMA)

## platformio.ini(完全形)

```ini
[platformio]
default_envs = cores3

[cores3_base]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/55.03.311/platform-espressif32.zip
board = m5stack-cores3
; memory_type は指定しない(CoreS3のPSRAMはQSPI 8MB。qio_opi指定はPSRAM初期化失敗)
framework = arduino
board_build.partitions = default_16MB.csv
monitor_speed = 115200
build_flags =
    -DBOARD_HAS_PSRAM
    -DCORE_DEBUG_LEVEL=3
    ; S3 SIMDカーネル起因の異常時のみ切り分け用: -DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN_S3=0
lib_deps =
    m5stack/M5Unified@^0.2.19

[env:cores3]
extends = cores3_base
build_src_filter = +<*> -<collect/>

[env:cores3-collect]
extends = cores3_base
build_src_filter = +<collect/> +<camera/>

[env:cores3-legacy]           ; pioarduinoで問題発生時のフォールバック(Arduino 2.0.17)
extends = cores3_base
platform = espressif32@6.12.0

[env:native]                  ; 任意(MSYS2 GCC導入後に使用可)
platform = native
build_flags = -std=gnu++17
test_filter = test_logic
```

## カメラ初期化(確定コード・CoreS3ピン)

```cpp
// src/camera/Camera.cpp(骨子)— M5Stack公式GC0308.cppと同じrelease方式
#include <M5Unified.h>
#include <esp_camera.h>
bool CameraInit() {
    // 前提: M5.begin()済み(AXP2101がカメラ電源ALDO3を自動ON)
    M5.In_I2C.release();  // ★内部I2CをSCCBと共有するための公式手順
    camera_config_t c = {};
    c.pin_pwdn = -1; c.pin_reset = -1; c.pin_xclk = -1;   // XCLKは基板側供給
    c.pin_sccb_sda = 12; c.pin_sccb_scl = 11;             // 内部I2Cと同一ピン
    c.pin_d0 = 39; c.pin_d1 = 40; c.pin_d2 = 41; c.pin_d3 = 42;
    c.pin_d4 = 15; c.pin_d5 = 16; c.pin_d6 = 48; c.pin_d7 = 47;
    c.pin_vsync = 46; c.pin_href = 38; c.pin_pclk = 45;
    c.xclk_freq_hz = 20000000;
    c.ledc_timer = LEDC_TIMER_0; c.ledc_channel = LEDC_CHANNEL_0;
    c.pixel_format = PIXFORMAT_RGB565;
    c.frame_size = FRAMESIZE_QVGA;
    c.fb_count = 2; c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;
    c.sccb_i2c_port = -1;
    return esp_camera_init(&c) == ESP_OK;
}
```

## EI推論(M2で実装する骨子)

```cpp
// src/detect/EIDetector.cpp の核心部
// QVGA RGB565(ビッグエンディアン) → 中央240×240 → 96×96 RGB888(最近傍)
static uint8_t s_rgb888[96 * 96 * 3];
static bool capture_to_rgb888() {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) return false;
    const uint16_t* src = (const uint16_t*)fb->buf;
    constexpr int kCrop = 240, kOffX = 40;
    uint8_t* dst = s_rgb888;
    for (int y = 0; y < 96; ++y) {
        const uint16_t* row = src + (y * kCrop / 96) * 320 + kOffX;
        for (int x = 0; x < 96; ++x) {
            uint16_t p = __builtin_bswap16(row[x * kCrop / 96]);  // ★スワップ必須
            *dst++ = (p >> 8) & 0xF8; *dst++ = (p >> 3) & 0xFC; *dst++ = (p << 3) & 0xF8;
        }
    }
    esp_camera_fb_return(fb);  // 推論前に返却(バッファ回転を止めない)
    return true;
}
// EI signal_t: 1ピクセル = float((r<<16)|(g<<8)|b)
static int ei_get_data(size_t offset, size_t length, float* out) {
    const uint8_t* p = s_rgb888 + offset * 3;
    for (size_t i = 0; i < length; ++i, p += 3) out[i] = (float)((p[0] << 16) | (p[1] << 8) | p[2]);
    return 0;
}
// 推論タスク(Core0): run_classifier → 最高信頼度boxをDetection化 → xQueueOverwrite
// 起動: xTaskCreatePinnedToCore(inference_task, "infer", 8192, nullptr, 2, nullptr, 0);
// FOMOのbb.value==0はスキップ。cx=(bb.x+bb.width*0.5)/96 で正規化。
// ログ: result.timing.dsp / result.timing.classification (ms)
```

---

## マイルストーン別タスク

### M0: カメラ+ビープ疎通 — 最大リスクをここで潰す(仕様§10 M0)

- [ ] Task 0-0: 本計画を `docs/superpowers/plans/2026-08-08-stackeye-mvp.md` に保存しコミット
- [ ] Task 0-1: platformio.ini を上記完全形に更新 → `pio run -e cores3` ビルド成功(pioarduinoの初回DLあり)
- [ ] Task 0-2: main.cpp: `M5.begin()` + タッチ座標シリアル出力 + タッチで「ピピッ!」(2kHz 80ms→2.7kHz 120ms, setVolume(255)) → 実機で音とタッチ確認、コミット
- [ ] Task 0-3: `src/camera/Camera.{h,cpp}` 実装(上記確定コード)+ QVGAプレビューをLCD表示(`M5.Display.pushImage`+`setSwapBytes(true)`)+ fps/ヒープ残量シリアルログ → 実機でプレビュー確認
- [ ] Task 0-4: **M0ゲート確認**: プレビュー表示中にタッチ反応とビープが同時機能(=I2C共存実証)、10分連続でフリーズなし、「DMA interrupt allocation failed」なし(出た場合: 初期化順確認→legacy envで切り分け)→ コミット
- [ ] Task 0-5: SDマウント(`SD.begin(GPIO_NUM_4, SPI, 25000000)`)+ `fmt2jpg()` で1枚保存(収集ファーム先行検証。SD書込中はLCD描画停止)→ コミット

### M1: ひとつ目+状態機械(認識はダミー)(仕様§10 M1)

- [ ] Task 1-1: `lib/stackeye_logic/` に StateMachine をテスト駆動で実装。`test/test_logic/test_state_machine.cpp` に全遷移+アクション出力の網羅テスト(S0→S1→S2→S3→S4→S2/S1、DIM、未定義イベント無視)→ `pio test -e cores3` グリーン → コミット
- [ ] Task 1-2: DetectionFilter をテスト駆動で実装。テスト: 3連続0.80以上で確定(1回だけtrue)/2連続+低信頼度でリセット/400ms超のフレームギャップでリセット/座標が3フレーム平均/ラベル不一致リセット → グリーン → コミット
- [ ] Task 1-3: EyeFace実装(かわいい系、上記仕様。PSRAMスプライト)。S0/S1/S2/S3/S4の表情+視線API `setGaze(cx, cy)` → 実機で表情切替デモ+**fps実測15以上**(未達なら8bitパレット化)→ コミット
- [ ] Task 1-4: Notifier実装(発見音・選択音・白⇔黄フラッシュ3回≒1.2s、非ブロッキング進行)→ コミット
- [ ] Task 1-5: TargetSelectUI実装(品目1の1択リスト+タッチで選択音)→ コミット
- [ ] Task 1-6: DummyDetector(5〜10秒ごと乱数座標で3フレーム分の擬似検出を生成)+ main.cpp統合(タッチ/長押し判定・S0の3分DIMタイマー含む)→ **M1ゲート**: 実機でS0→S1→S2→S3→S4→(タッチ)S2→(長押し)S1の一巡、アニメ15fps維持 → コミット

### M2: Edge Impulse統合(1品目)(仕様§10 M2)

- [ ] Task 2-1: `src/collect/main_collect.cpp` 実装: 画面にプレビュー+撮影カウンタ表示、タッチで撮影→中央240×240クロップ→`fmt2jpg`(quality 80)→SD保存(連番ファイル名、**保存中はLCD更新停止**)。プレビュー時に30〜60cmの距離目安ガイド枠を表示 → `pio run -e cores3-collect` で実機確認、コミット
- [ ] Task 2-2: 【ユーザー作業・手順書を docs/data_collection.md に作成】M5StickC Plusを距離30〜60cm・背景3種・照明2条件・6面の向きで60〜100枚撮影。ネガティブ(CoreS3本体・StickC無印・オレンジ系アクセサリ・背景のみ)を全体の3〜4割。`edge-impulse-uploader` またはStudioドラッグ&ドロップでアップロード → FOMO(MobileNetV2 0.35, 96×96, RGB)学習 → **int8量子化(Quantized)でArduinoライブラリをエクスポート**
- [ ] Task 2-3: エクスポートzipを `lib/stackeye_inferencing/` に展開(library.propertiesが直下)→ ビルド統合(初回コンパイル数分。リンクエラー時のみ `lib_archive = no`)→ コミット
- [ ] Task 2-4: EIDetector実装(上記骨子: Core0タスク+キュー+poll)。検証モードでシリアルに `{label, conf, cx, cy, dsp_ms, cls_ms}` を毎フレーム出力 → **M2ゲート**: 推論≦150ms/フレーム、保証域30〜60cmで信頼度0.80超が安定発生、arena確保成功(失敗時: `EI_IMPULSE_TFLITE_ARENA_ALLOC_FAILED=-6` → metadata確認)。異常な誤検出/クラッシュ時は `-DEI_CLASSIFIER_TFLITE_ENABLE_ESP_NN_S3=0` で切り分け → コミット

### M3: 結合=MVP完成(仕様§10 M3)

- [ ] Task 3-1: `USE_DUMMY_DETECTOR=false` でEIDetector+DetectionFilter+StateMachine+EyeFace視線を接続(Dummy切替は維持)→ 実機で「かざす→1秒以内にピピッ!→画面を返すとドヤ顔」確認
- [ ] Task 3-2: 視線方向の実機キャリブレーション(StickCを左に置いたとき瞳が正しい方向を向くか→ `GAZE_MIRROR_X` 決定)、S3演出タイミング微調整 → コミット
- [ ] Task 3-3: 計測モード実装(検出イベントのタイムスタンプ・信頼度・`ESP.getFreeHeap()/getFreePsram()` 定期ログ)→ **M3ゲート=§8受け入れ基準の簡易計測**: 視野進入→1秒以内発見音 / 誤報≦1回/分(探し物なし1分走査) / 検出8/10回 / 30分連続稼働でヒープ減少なし → 結果を docs/acceptance_m3.md に記録、コミット

### M4: 拡張(概要のみ — M3実測後に別途詳細計画)

- 品目2〜3選定・撮影・マルチクラスFOMO再学習、TargetSelectUIの複数品目対応(StateMachine/IDetectorは対応済み設計)
- §8受け入れ基準の本計測とチューニング(しきい値・フレーム数・EON Tuner)、デモ運用手順書

## 検証方法(全体)

- ロジック: `pio test -e cores3`(実機Unity)。ビルド: `pio run -e cores3` / `-e cores3-collect`
- 実機挙動: 各マイルストーンのゲート条件(M0: I2C共存+10分安定 / M1: 全状態一巡+15fps / M2: 推論≦150ms+0.80超 / M3: §8簡易計測)
- 長期安定: M3計測モードでヒープ/PSRAMログを30分監視

## 実行方式(承認後)

subagent-driven development(タスク毎に新しいサブエージェント+レビュー)を推奨。ただしM0/M2/M3は実機確認・ユーザー作業(書き込み・撮影・EI Studio操作)を挟むため、実機ゲートは都度ユーザーと確認しながら進める。

## 主要情報源(技術検証)

- ピン定義・release方式: github.com/m5stack/M5CoreS3(GC0308.cpp)/ docs.m5stack.com/en/core/CoreS3
- 動作実証: github.com/GOB52/M5StackCoreS3_CameraWebServer / gob_GC0308
- esp32-camera GC0308対応(v2.1.5)・SCCB所有権修正: github.com/espressif/esp32-camera/releases
- pioarduino 55.03.311: github.com/pioarduino/platform-espressif32/releases
- EI PlatformIO統合例: github.com/edgeimpulse/esp32-platformio-edge-impulse-standalone-example
- FOMO RAM ~240KB: edgeimpulse.com/blog/announcing-fomo-faster-objects-more-objects
- PSRAM pushSprite実測(~32ms): akibabara.com/blog/8289.html
- CoreS3 PSRAM=QSPI: espboards.dev/esp32/m5stack-cores3
