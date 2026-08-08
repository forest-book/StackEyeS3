# StackEye データ収集 & Edge Impulse 学習手順書(Task 2-2)

対象: 品目1 = **M5StickC Plus**(仕様§7)/ 使用ファーム: `cores3-collect`(収集専用)

## 0. 準備

- CoreS3 に microSD(FAT32)挿入済みであること
- 収集ファームの書き込みは Claude Code 側で実施(`pio run -e cores3-collect -t upload`)
- 画面の見方:
  - **緑の枠**: この中だけが保存される(中央240×240)。枠の外は写らない
  - **左上**: 通算保存枚数
  - **右上 SAVE**: タッチで撮影(成功=ピッ+緑バナー / 失敗=低い音+赤バナー)

## 1. 撮影プロトコル(仕様§7準拠)

### ポジティブ(M5StickC Plusが写っている): 60〜100枚

各条件を掛け合わせて、1条件あたり2〜4枚ずつ:

| 条件 | バリエーション |
|---|---|
| 距離 | **30〜60cm**(緑枠の幅に対してStickCが1/6〜1/3くらいに見える距離) |
| 背景 | **3種類以上**(机・床・棚など) |
| 照明 | **2条件以上**(昼光・室内灯) |
| 向き | **6面すべて**+斜め(前面の黒い画面側も必ず含める。仕様§7) |
| 位置 | 枠の中央だけでなく、端・隅にも配置 |

コツ:
- ピンボケ・ブレも数枚は混ざってOK(実運用もブレるため)
- StickCが枠から見切れているカットも1〜2割あるとロバストになる

### ネガティブ(StickCが写っていない): 全体の3〜4割(30〜50枚)

- 背景のみ(上と同じ机・床・棚)
- **紛らわしい物**(仕様§7で必須): CoreS3本体、(あれば)StickC無印、オレンジ色の小物・ケーブル等

## 2. PCへの取り込み

1. CoreS3の電源を切り、microSDをPCへ
2. `/collect/` フォルダの `img_XXXX.jpg` をPCの作業フォルダへコピー
3. **ポジティブとネガティブを別フォルダに仕分け**しておくと後の作業が楽

## 3. Edge Impulse Studio での学習

1. https://studio.edgeimpulse.com でアカウント作成 → 新規プロジェクト(例: `stackeye`)
2. **ラベリング方式を設定**: Dashboard → Project info → **Labeling method = Bounding boxes (object detection)**
3. **アップロード**: Data acquisition → Upload data
   - ポジティブ・ネガティブとも全部アップロード(Training/Testの自動split = 80/20 のままでOK)
4. **ラベリング**: Data acquisition → **Labeling queue**
   - 各画像のStickCを箱で囲む → ラベル名 **`stickc`**(小文字推奨)→ Save
   - ネガティブ画像は箱を描かずに Save(「何もない」教師データになる)
   - ※AI支援(object tracking)が効くので連続した画像は自動追従されます
5. **Impulse設計**: Impulse design → Create impulse
   - Image data: **96×96**、Resize mode: Squash(元が正方形なのでどれでも同じ)
   - Processing block: **Image**
   - Learning block: **Object Detection (Images)**
   - → Save impulse
6. **特徴量生成**: Image タブ → Color depth: **RGB** → Save parameters → Generate features
7. **学習**: Object detection タブ
   - Model: **FOMO (MobileNetV2 0.35)** を選択(デフォルトのFOMOでOK)
   - Training cycles: 60 / Learning rate: デフォルト → **Start training**
   - F1スコアを確認(0.8以上が目安。低い場合は撮影を追加)
8. **テスト**: Model testing → Classify all で汎化を確認
9. **エクスポート**: Deployment → **Arduino library** を検索選択
   - **Model optimizations: Quantized (int8)** ← 必須(ESP32-S3のアセンブリ最適化の条件)
   - Build → zip がダウンロードされる

## 4. 完了報告

ダウンロードした zip のパスを Claude Code に伝えてください(例: `C:\Users\alfhe\Downloads\ei-stackeye-arduino-1.0.1.zip`)。
以降(lib/への展開・ビルド統合・EIDetector実装)は Task 2-3/2-4 で自動的に進めます。

## 受け入れ基準との関係(仕様§8)

- 保証域30〜60cmでの検出率・誤報は**この学習データの質でほぼ決まります**
- 特にネガティブに「CoreS3本体・オレンジ色の物」を入れ忘れると、M5系イベントのデモで誤検出しやすくなります(仕様§7の注意書き)
