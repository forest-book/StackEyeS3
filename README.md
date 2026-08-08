# 👁 StackEye

> 人間は慌てていると目の前の探し物を見逃す。機械は慌てない。

M5Stack CoreS3 **1台だけ**で動く、探し物発見デバイス。あたりをかざすと、内蔵カメラで探し物を見つけた瞬間に**音**と**画面フラッシュ**、そして**ひとつ目アイコンの視線**で知らせてくれます。

`M5Stack CoreS3` ・ `ESP32-S3` ・ `Edge Impulse FOMO (MobileNetV2 0.35)` ・ `PlatformIO + M5Unified` ・ `MIT`

![StackEye が M5StickC Plus を発見した瞬間。画面が黄色くフラッシュし、ひとつ目が見開いている](docs/images/hero.jpg)

*発見の瞬間。画面フラッシュとひとつ目の見開きで知らせる（手前が探し物の M5StickC Plus）。*

---

## English summary

*(Main documentation below is written in Japanese.)*

**StackEye** is a self-contained "lost object finder" running entirely on a single M5Stack CoreS3 — no companion PC, no cloud, no extra hardware. It runs an Edge Impulse FOMO model on the built-in GC0308 camera, and when it spots the registered object it tells you with a chirp, a screen flash, and a single cartoon eye that glances toward wherever the object is.

| | |
|---|---|
| Board | M5Stack CoreS3 (ESP32-S3, 8 MB QSPI PSRAM, 16 MB flash) |
| Model | Edge Impulse FOMO (MobileNetV2 0.35), 96×96 RGB, int8 quantized |
| Inference | ~228 ms/frame (~4.3 fps) on Core 0 with ESP-NN |
| UI | ~16 fps eye animation on Core 1, full-screen 16-bit sprite |
| Eye themes | `NORMAL` / `GYARU` (Heisei-era Japanese *gyaru* makeup) — switched on-device, persisted in NVS |
| Working range | 30–60 cm (for the reference target, an M5StickC Plus) |
| Toolchain | PlatformIO + Arduino framework + M5Unified |

---

## 何をするものか

探し物が見つからないのは、たいてい**手元**です。「灯台下暗し」の死角を機械の目で確かめる——StackEye は遠くを広く走査する道具ではなく、**目の前を確かめる道具**として設計されています。

通知の主役は**音**です。スキャン中は画面が自分から見えない姿勢になるため、発見は「ピピッ!」で即座に伝えます。そして画面を返すと、「見つけた!」顔のひとつ目がこちらを見ている——これが基本体験です。

<!--
撮影後にこの節のコメントを外してください。
docs/images/demo.gif — S2のキョロキョロ → StickC をかざす → フラッシュ+視線が寄るまで、5秒程度。
![探索から発見まで](docs/images/demo.gif)
-->

### 状態遷移(全5状態)

| # | 状態 | 目の表情 | 音 | 遷移条件 |
|---|------|---------|----|---------|
| S0 | 起動/待機 | まばたき | なし | タッチ → S1 |
| S1 | ターゲット選択 | 選択肢を見回す | 選択音(ピッ) | 品目タッチ → S2(右上のボタンは目のテーマ切替で、状態は変わりません) |
| S2 | 探索中 | キョロキョロ(スキャンアニメ) | 無音 | 確定検出 → S3 |
| S3 | 発見! | 瞳が検出方向に寄る+見開き | ピピッ!+画面フラッシュ | 自動 → S4 |
| S4 | 発見顔保持 | 「見つけた!」顔を保持 | なし | タッチ → S2(再探索)/ 長押し → S1 |

S3 → S4 の「発見顔保持」がこの作品の見せ場です。発見後に鳴り続けることはなく、一度だけ通知して表情を保持します。ユーザーが画面を自分に向けたときにドヤ顔が見える、という寸法。

FOMO が返す検出中心座標は、そのまま**瞳の視線方向**に流用しています。「あっち」と目で示してくれます。

### 目のテーマ

顔は 2 種類から選べます。S1(ターゲット選択)画面の**右上のボタン**を押すたびに切り替わり、選択は NVS に保存されるので電源を切っても覚えています。S1 では目も表示されているので、その場がプレビューを兼ねます。

| テーマ | 見た目 |
|---|---|
| `NORMAL` | MVP からの標準の目。黒背景に白目・瞳・ハイライト 2 点 |
| `GYARU` | **平成ギャル**。極太アイライン+目尻の跳ね上げ、上下のつけまつげ、青→ピンクのラメアイシャドウ。地色は日焼け肌、発見フラッシュはマゼンタ⇔シアン |

まばたきの間隔・視線の動き・S3/S4 の演出タイミングは**両テーマで完全に共通**です。テーマが差し替えるのは見た目だけで、アニメーションの挙動には一切関与しません(後述の `IEyeStyle`)。

<!--
撮影後にこの節のコメントを外してください。
docs/images/themes.jpg — NORMAL と GYARU を並べた比較。
![2つの目のテーマ](docs/images/themes.jpg)
-->

---

## 必要なもの

- **M5Stack CoreS3** — カメラ・スピーカー・タッチ・LCD すべて内蔵。**追加ハードウェアは不要**です
- **PlatformIO**(VS Code 拡張または CLI)
- 探し物の実物 — 同梱の学習済みモデルをそのまま使う場合は **M5StickC Plus**
- microSD カード(FAT32)— 自分で学習データを集める場合のみ

---

## Getting Started

```bash
git clone https://github.com/forest-book/StackEyeS3.git
cd StackEyeS3
pio run -e cores3 -t upload
```

初回ビルドはツールチェーンのダウンロードが走るため時間がかかります。

| やること | コマンド |
|---|---|
| ビルド | `pio run -e cores3` |
| 書き込み | `pio run -e cores3 -t upload` |
| シリアルモニタ | `pio device monitor -b 115200` |
| ロジックテスト(実機で実行) | `pio test -e cores3` |
| データ収集ファームを書き込み | `pio run -e cores3-collect -t upload` |

書き込んだら、画面をタッチ → 品目を選ぶ → CoreS3 の背面カメラをあたりに向けて動かします。

### ビルド環境

`platformio.ini` に 4 つの env があります。

| env | 用途 |
|---|---|
| `cores3` | **本体ファーム**(デフォルト) |
| `cores3-collect` | 学習データ収集専用ファーム。タッチで撮影 → SD に JPEG 保存 |
| `cores3-legacy` | pioarduino で問題が出たときのフォールバック(espressif32@6.12.0) |
| `native` | ロジックのホスト実行用。ネイティブ GCC があれば動きますが、作者の環境(Windows)は未導入のため**実機テストが既定**です |

ロジックテスト(`lib/stackeye_logic/` の状態機械とデバウンス)は Unity で書かれており、`pio test -e cores3` で実機に書き込んで実行されます。単体で走らせるなら `pio test -e cores3 -f test_state_machine`。

> **Windows の方へ**: cp932 コンソールだと esptool の進捗バーが `UnicodeEncodeError` を起こしてアップロードが固まることがあります。その場合は同一コマンド内で `$env:PYTHONIOENCODING='utf-8'; $env:PLATFORMIO_DISABLE_PROGRESSBAR='true'` を設定してから実行してください。

---

## 自分の探し物で学習させる

同梱モデルは M5StickC Plus 専用(ラベル `stickc` の単一クラス)です。別の物を探させるには再学習が必要です。詳細手順は **[docs/data_collection.md](docs/data_collection.md)** にあります。要点だけ:

1. `cores3-collect` を書き込み、CoreS3 自身のカメラで撮る(センサー特性が一致するのが利点)。ポジティブ 60〜100 枚、ネガティブ 3〜4 割
2. Edge Impulse Studio で **Bounding boxes (object detection)** としてラベリング
3. Impulse は **96×96 / RGB / FOMO (MobileNetV2 0.35)**
4. Deployment → Arduino library、**Model optimizations は Quantized (int8) 必須**(ESP32-S3 のアセンブリ最適化の条件)
5. 展開して `lib/stackeye_inferencing/` を丸ごと差し替え

差し替え時の注意:

- **`src/detect/ei_porting_padded.cpp` は消さないでください。** ESP-NN の S3 カーネル対策です(後述)
- 複数ラベルに拡張する場合は、`src/detect/EIDetector.cpp` が `labelId = 0` 固定になっているので直す必要があります
- ネガティブ画像に「紛らわしい物」(他の M5 デバイス、オレンジ色の小物)を入れないと、M5 系イベントのデモで誤検出しやすくなります

---

## アーキテクチャ

推論(重い・遅い)と UI アニメーション(軽い・止めたくない)を **2 コアに分離**し、深さ 1 のキューで繋いでいます。

```mermaid
flowchart TD
    subgraph C0["Core 0 — 推論タスク (EIDetector)"]
        A["カメラ fb 取得"] --> B["中央 240×240 クロップ<br/>→ 96×96 RGB888"]
        B --> C["run_classifier (FOMO)"]
        C --> D["Detection<br/>found / confidence / cx,cy / t"]
    end

    subgraph C1["Core 1 — UI ループ (main.cpp)"]
        E["poll()"] --> F["DetectionFilter<br/>0.80 × 2フレーム連続"]
        T["タッチ入力"] --> G["Event"]
        F --> G
        M["タイマー"] --> G
        G --> H["StateMachine.handleEvent()"]
        H -->|"Actions ビットマスク"| I["applyActions()<br/>音・輝度・演出開始"]
        H --> J["EyeFace.draw()<br/>→ IEyeStyle (NORMAL / GYARU)<br/>→ push()"]
    end

    D -->|"xQueueOverwrite (深さ1)"| E
```

設計上の要点は 4 つです。

- **ハードウェアに触るのは Core 1 だけ。** `StateMachine` は状態を変えて `Actions` ビットマスクを返すだけで、その解釈(スピーカー・輝度・演出開始)は `main.cpp` の `applyActions()` が一手に引き受けます。おかげで状態機械は Arduino API から完全に独立し、そのままユニットテストできます
- **深さ 1 キュー + `xQueueOverwrite`** なので、UI は常に**最新の推論結果だけ**を見ます。古いフレームを掴むと視線演出がズレるため
- **検出は `IDetector` の裏**(非ブロッキング `poll()`)。将来 UnitV2 等の外部カメラモジュールへ差し替えられる境界として切ってあります。乱数で動く `DummyDetector` も同じ IF で残してあり、カメラなしで UI 開発ができます
- **目のアニメ計算と見た目も分離。** `EyeFace` はまばたき・視線・スケールを計算して `EyeFrame`(そのフレームの目の状態)を組み立てるだけで、実際の描画は `IEyeStyle` の実装(`DefaultEyeStyle` / `GyaruEyeStyle`)に委譲します。テーマを増やしてもアニメーションの挙動が分岐しないので、まばたき間隔や発見演出のタイミングが揃ったままになります

### ディレクトリ

| パス | 中身 |
|---|---|
| `lib/stackeye_logic/` | **Arduino API 非依存**の純ロジック。状態機械・デバウンス・`Detection` 型。時刻は引数注入 |
| `src/detect/` | `IDetector` 抽象と実装(`EIDetector` / `DummyDetector`)、ESP-NN 対策の porting 上書き |
| `src/camera/` | GC0308 の初期化(SCCB と内部 I2C の共有対応) |
| `src/ui/` | ひとつ目描画・発見演出・ターゲット選択 UI。見た目は `IEyeStyle` に分離 |
| `src/settings/` | 目のテーマの永続化(NVS) |
| `src/collect/` | データ収集ファーム(本体ファームには一切依存しない) |
| `src/config.h` | しきい値・タイミング・音・演出定数の**唯一の置き場** |
| `lib/stackeye_inferencing/` | Edge Impulse がエクスポートした生成物(手を入れない) |
| `test/` | Unity によるロジックテスト |

<!--
撮影後にこの節のコメントを外してください。
docs/images/collect.jpg — 収集ファームの画面。緑のクロップ枠と右上の SAVE ボタンが写っているところ。
![データ収集ファームの画面](docs/images/collect.jpg)
-->

---

## 実測性能

30 分の連続稼働を含む受け入れ計測の結果です。詳細と計測方法は **[docs/acceptance_m3.md](docs/acceptance_m3.md)**。

| 基準 | 実測 | |
|---|---|---|
| 検出率(保証域 30〜60cm、良好照明で 8/10 以上) | **10/10**(2 回の計測とも) | ✅ |
| 視野に入ってから 1 秒以内に発見音 | 5/10(最速 289 ms、中央値約 1.3 秒) | ⚠️ 部分達成 |
| 探し物なしで 1 分走査して誤報 1 回以下 | 放置 31 分で 3 回 ≒ **0.1 回/分** | ✅ |
| 連続稼働 30 分(熱・メモリリークなし) | **31 分クラッシュゼロ、内部ヒープ完全一定** | ✅ |

- 推論: dsp 7 ms + classification 約 222 ms = **約 228 ms/フレーム**(ESP-NN 有効、Core 0)
- UI: **16 fps**(推論並走時、目標 15 fps 以上)

**未達の項目も隠さず書いておきます。** 「1 秒以内」が 5/10 に留まっているのは推論速度そのものより、信頼度が 0.80 に達するまでの時間が支配的で、つまりモデルの頑健性の問題です。また、室内の特定の物体を StickC と高信頼度(0.96)で誤認するケースがあり、これはしきい値やデバウンスでは防げません。どちらも**再学習で対処すべき**と結論しています(下記「今後」)。

なお `DETECT_FRAMES` は仕様の初期値 3 から、実測に基づき **2 に緩和**しました(3 連続では信頼度の揺らぎでリセットされ、10 試行中 6 回が 1 秒を超えたため)。

---

## ハマりどころ(ESP32-S3 + Edge Impulse)

同じ構成で作る人向けに、実機で踏み抜いた地雷と対処を残しておきます。いずれも該当コードのコメントに背景を書いてあります。

**1. カメラのフレームバッファを PSRAM に置くとリブートループする**
症状: `cam_hal: FB-OVF` / `FB-SIZE mismatch` が出た後にヒープ破壊 → 再起動の無限ループ。
原因: 推論の flash/PSRAM トラフィックと帯域が競合してフレームが落ちる。
対処: fb を**内部 DRAM に 1 枚**(`CAMERA_FB_IN_DRAM` + `fb_count=1` + `CAMERA_GRAB_WHEN_EMPTY`)。→ `src/camera/Camera.cpp`

**2. ESP-NN の ESP32-S3 ベクトルカーネルが tensor arena 直後のヒープヘッダを壊す**
症状: `CORRUPT HEAP: Expected 0xabba1234` / `assert failed: multi_heap_free`。arena 解放時に毎回クラッシュ。
原因: 16 バイト単位のベクトルストアがテンソル末尾をはみ出して書く。
対処: SDK の弱シンボル `ei_malloc` / `ei_calloc` を**末尾 128 B パディング付きで上書き**。SDK 無改変・性能も維持できます。→ `src/detect/ei_porting_padded.cpp`

**3. 推論タスクが yield しないとタスク WDT で abort する**
原因: IDLE0 タスクが餓死する。
対処: 推論ループごとに `vTaskDelay(10ms)`。→ `src/detect/EIDetector.cpp`

**4. `board_build.arduino.memory_type = qio_opi` を指定すると PSRAM 初期化に失敗する**
CoreS3 の PSRAM は Octal ではなく **QSPI 8MB** です。**指定しない**のが正解。→ `platformio.ini`

**5. esp32-camera の RGB565 出力はビッグエンディアン**
変換時の `__builtin_bswap16` を忘れると色が壊れ、推論精度が出ません(LCD プレビュー時は `setSwapBytes(true)`)。→ `src/detect/EIDetector.cpp`

**6. カメラの SCCB は内部 I2C を AXP2101・タッチ・スピーカーと共有している**
`M5.begin()` → **`M5.In_I2C.release()`** → `esp_camera_init()` の順序が必須。なお I2C を使うのは `esp_camera_init()` と `sensor->set_*()` だけで `esp_camera_fb_get()` は使わないため、「init と set_* は UI コアからのみ呼ぶ」という規約にすれば推論タスクとの競合は構造的に起きません。

全リスト(SD と LCD の SPI バス共有など)は [CLAUDE.md](CLAUDE.md) にまとめてあります。

---

## 今後

**モデル側(効果が大きい順)**

1. 誤報を起こした物体をネガティブに追加 + 撮影バリエーション(角度・距離・ブレ)を増やして再学習 — 検出の頑健性と誤報を同時に改善
2. EON Tuner / モデル軽量化で推論 150 ms 以下に — 「1 秒以内」率の向上
3. 再学習後にしきい値とフレーム数を再チューニング

**機能**

- 品目 2〜3 の追加(鍵束、リモコン等)とマルチクラス化
- 金属探知機風の「近い/遠い」連続音
- HY2.0 ポートに外付け RGB LED を足して、本物の「光」で知らせる
- UnitV2 の追加による、その場登録とカメラ/画面の向き分離

---

## ドキュメント

| ファイル | 内容 |
|---|---|
| [docs/StackEye_MVP仕様書_v0.2.md](docs/StackEye_MVP仕様書_v0.2.md) | MVP 仕様書。コード内コメントの「仕様§N」はこの節番号を指します |
| [docs/acceptance_m3.md](docs/acceptance_m3.md) | 受け入れ計測レポート(実測値・解決した実機問題) |
| [docs/data_collection.md](docs/data_collection.md) | データ収集と Edge Impulse 学習の手順書 |
| [CLAUDE.md](CLAUDE.md) | 開発時の詳細(コマンド・アーキテクチャ・ハマりどころ全リスト) |

---

## License

自作コード(`src/`、`lib/stackeye_logic/`、`test/`、`docs/`)は **MIT License** です。[LICENSE](LICENSE) を参照してください。

**`lib/stackeye_inferencing/` は対象外です。** これは Edge Impulse Studio がエクスポートした生成物(Edge Impulse SDK・TensorFlow Lite Micro・ESP-NN・CMSIS 等を含む)で、**BSD 3-Clause Clear をはじめとする同梱各ライブラリのライセンス**に従います。詳細は `lib/stackeye_inferencing/src/edge-impulse-sdk/LICENSE` および各サブディレクトリの LICENSE ファイルを参照してください。学習済みモデル本体もこのエクスポート物に含まれます。
