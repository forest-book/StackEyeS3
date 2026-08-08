# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## プロジェクト概要

StackEye — M5Stack CoreS3(ESP32-S3)単体で動く「探し物発見デバイス」。内蔵カメラで Edge Impulse FOMO 推論を回し、登録した物(品目1 = M5StickC Plus、ラベル `stickc`)を見つけたら音+画面フラッシュ+ひとつ目アイコンの視線で知らせる。MVP(M0〜M3)は完成済み。

`docs/StackEye_MVP仕様書_v0.2.md` が唯一の仕様書。コード内コメントの「仕様§N」はこの文書の節番号を指すので、検出パラメータ・状態遷移・演出まわりを変更する前に該当節を読むこと。実測値と既知の課題は `docs/acceptance_m3.md`(M3受け入れ計測レポート)にある。

## コマンド

pio は PATH に無い。**必ず** UTF-8 とプログレスバー無効を同一コマンドで設定する(cp932 コンソールで esptool の進捗バーが UnicodeEncodeError を起こし、アップロードが数十分ハングする):

```powershell
$env:PYTHONIOENCODING='utf-8'; $env:PLATFORMIO_DISABLE_PROGRESSBAR='true'; & "C:\Users\alfhe\.platformio\penv\Scripts\pio.exe" run -e cores3
```

以降 `pio` は上記のフルパス+環境変数付き実行を指す。

| 目的 | コマンド |
|---|---|
| 本体ビルド | `pio run -e cores3` |
| 本体書き込み | `pio run -e cores3 -t upload` |
| シリアルモニタ | `pio device monitor -b 115200` |
| データ収集ファーム | `pio run -e cores3-collect -t upload` |
| ロジックテスト(実機) | `pio test -e cores3` |
| 単一テストのみ | `pio test -e cores3 -f test_state_machine`(`-f test_detection_filter`) |

- **テストは実機実行**。`env:native` は用意してあるがこの開発機にはネイティブ GCC が無く動かない。`pio test -e cores3` は各テストディレクトリを個別にビルド・書き込み・実行する(`test_build_src` はデフォルト false なので `src/` の `setup()/loop()` とは衝突しない)。
- `pio test` のシリアルリーダーは CDC 再列挙で `ClearCommError` を出して壊れやすい。**アップロード成功後の転送層の問題であり、テスト自体は通っていることが多い**。USB が消えたらケーブル抜き差し。
- シリアルを .NET SerialPort 等で直接開くと DTR/RTS の初期状態で S3 が**ダウンロードモードに入り画面が黒くなる**ことがある。復旧: `esptool --chip esp32s3 --port COM5 --after hard-reset chip-id`。

## ビルド環境の構成(platformio.ini)

- `cores3`(default) — 本体。`build_src_filter` で `src/collect/` を除外
- `cores3-collect` — 学習データ収集専用ファーム(`src/collect/` + `src/camera/` のみ)。本体ファームには一切依存しない
- `cores3-legacy` — pioarduino で問題が出た時のフォールバック(espressif32@6.12.0)
- `board_build.arduino.memory_type` は**指定しない**。CoreS3 の PSRAM は QSPI 8MB で、`qio_opi` を指定すると PSRAM 初期化に失敗する

## アーキテクチャ

### 2コア分離とデータフロー

```
Core0: inference_task (EIDetector.cpp)
   カメラfb取得 → 中央240x240クロップ → 96x96 RGB888 → run_classifier → Detection
                                                                            ↓ xQueueOverwrite(深さ1)
Core1: loop() (main.cpp)
   タッチ → Event ┐
   poll() → DetectionFilter → Event ┼→ StateMachine.handleEvent() → Actions(ビットマスク)
   タイマー       ┘                                                    ↓
                                            applyActions(): 音・輝度・演出開始 = ハード操作は全てここ
                                            EyeFace.draw() → canvas → push()
```

- 深さ1キュー+`xQueueOverwrite` なので、UI は常に**最新の推論結果だけ**を見る(古いフレームだと視線演出がズレる)。
- **ハードウェアに触るのは Core1 のみ**。`StateMachine` は状態を変えて `Actions` ビットマスクを返すだけで、その解釈(`M5.Speaker`、輝度、演出開始)は `main.cpp` の `applyActions()` が一手に引き受ける。この分離を崩さないこと。
- **I2C 規約**: SCCB(カメラ)は CoreS3 内部 I2C を AXP2101・タッチ・スピーカーと共有する。I2C が動くのは `esp_camera_init()` と `sensor->set_*()` だけで、`esp_camera_fb_get()` は I2C を使わない。→ **カメラの init と set_* は Core1 からのみ呼ぶ**規約により、推論タスクとの競合が構造的に起きない設計になっている。

### レイヤ

- `lib/stackeye_logic/` — **Arduino API 禁止**の純ロジック(`StateMachine`、`DetectionFilter`、`Detection`)。時刻は `Detection.timestampMs` / `uint32_t nowMs` として引数注入する。テスト対象はここだけ。
- `src/detect/` — `IDetector`(非ブロッキング `poll()`)の裏に推論を隠す。仕様§10 の「UnitV2 等への差し替え可能性」のための境界。`DummyDetector`(乱数)と `EIDetector`(実推論)は両方ビルドに含まれ、`config.h` の `USE_DUMMY_DETECTOR` で切り替える。
- `src/ui/` — `EyeFace`(全画面 16bit スプライトへ描画、`push()` は呼ばない)、`Notifier`(非ブロッキング演出。`justFinished()` は**読むとクリアされるので loop 内で1回だけ**呼ぶ)、`TargetSelectUI`(EyeFace の canvas に重ね描き)。
- **目の見た目は `IEyeStyle` に分離**。`EyeFace` はまばたき・視線・スケールを計算して `EyeFrame` を組み立てるだけで、描画は `DefaultEyeStyle` / `GyaruEyeStyle`(平成ギャル)へ委譲する。**アニメ挙動をテーマごとに分岐させないこと**(まばたき間隔や S4 の演出タイミングが揃わなくなる)。テーマ追加は `EyeTheme` への enum 追加 + Style クラス追加 + `EyeFace.cpp` の `styleFor()` に1行。選択は S1 のテーマボタンで切り替わり、`src/settings/ThemeStore`(NVS)に永続化される。
- `src/config.h` — しきい値・タイミング・音・`GAZE_MIRROR_X` などチューニング定数の**唯一の置き場**。マジックナンバーを他所に散らさない。
- `lib/stackeye_inferencing/` — Edge Impulse が生成した Arduino ライブラリの展開物。**手を入れない**(git には `src/model-parameters/`、`src/tflite-model/`、`stackeye_inferencing.h` のみ追跡)。

## ハマりどころ(実機で潰した罠。壊さないこと)

これらはすべて実機で再現した障害への対処。該当箇所のコメントに背景が書いてある。

1. **カメラ fb は内部 DRAM に置く**(`Camera.cpp`)。PSRAM 配置だと推論の flash/PSRAM トラフィックと帯域競合してフレーム欠落(`cam_hal: FB-OVF`)→ ヒープ破壊 → リブートループ。`fb_count=1` + `CAMERA_GRAB_WHEN_EMPTY` で運用。
2. **`ei_malloc/ei_calloc` の弱シンボル上書き**(`src/detect/ei_porting_padded.cpp`)。ESP-NN の ESP32-S3 ベクトルカーネルが tensor arena 直後のヒープヘッダを破壊する(`CORRUPT HEAP: Expected 0xabba1234`)ため、末尾 128B のパディングを足して吸収している。**このファイルを消すとクラッシュが再発する**。
3. **推論タスクには `vTaskDelay` が必須**(`EIDetector.cpp`)。無 yield だと IDLE0 が餓死してタスク WDT が 5 秒で abort する。
4. **`M5.begin()` → `M5.In_I2C.release()` → `esp_camera_init()` の順序**が必須(`Camera.cpp`)。カメラ電源(AXP2101 ALDO3)は `M5.begin()` が入れる。
5. **RGB565 はビッグエンディアン**。変換時の `__builtin_bswap16` を外すと色が壊れて精度が出ない(LCD プレビュー時は `setSwapBytes(true)`)。
6. **`EI_CLASSIFIER_TFLITE_ENABLE_ESP_NN_S3=0` は build_flags から効かない**。SDK が `#ifndef` ガード無しで上書きするため(`ei_classifier_config.h:96`)。ESP-NN 全体の無効化は可能だが推論が約4秒/回になる。
7. **SD と LCD は同一 SPI バス**(LCD の D/C が SD MISO と同一ピン)。収集ファームでは**SD 書き込み中に LCD 描画を一切行わない**構造にしてある。

## モデルの差し替え

Edge Impulse で再学習したら、**Quantized (int8)** で Arduino library をエクスポート(S3 アセンブリ最適化の条件)し、`lib/stackeye_inferencing/` を上書きする。`src/detect/ei_porting_padded.cpp` はそのまま残すこと(上記2)。ラベルが `stickc` 単一である前提で `EIDetector.cpp` が `labelId=0` 固定にしているため、多品目化する際はここも直す。学習データの撮影プロトコルは `docs/data_collection.md`。

## 実測値(M3時点、変更の影響判断用)

推論 228ms/フレーム(約4.3fps、ESP-NN 有効)/ UI 16fps / 検出率 10/10 / 発見1秒以内 5/10(中央値1.3秒)/ 環境誤報 0.1回/分 / 31分連続稼働でヒープ完全一定。`DETECT_FRAMES` は仕様§4の 3 から**実測に基づき 2 に緩和済み**(3連続では信頼度の揺らぎで 6/10 が1秒超え)。
