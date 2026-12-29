# DynamicWeather の進捗

完了は実装を確認した項目、未チェックは残作業。開発版であり、指示書の全完了条件は満たしていません。

## Phase 1　基盤

- [x] Runtime、Editor、Shaders を分離。単一 Actor、7 コンポーネント、World Subsystem、4 構造体、Preset、Provider、座標変換、Blueprint API とイベント
- [x] 15 個の編集可能な Data Asset。レベルに配置済みの太陽、大気、環境光、霧への参照
- [ ] 複数カメラごとの降水・音響。既存コンポーネントの設定復元

## Phase 2　時刻・大気

- [x] Sun Position、UTC と現地時刻、倍率、停止、日出没通知、大気散乱、Sky Light Real Time Capture
- [x] 8 系統の遷移カーブと中断・再指定
- [ ] 雲種の切り替え時の形状の連続補間。時刻ジャンプ時の履歴復元

## Phase 3　体積雲

- [x] 周期ノイズ、8 種の高度プロファイル、Weather Map、事前生成、独自 Volume Material、Conservative Density、移流と侵食
- [x] CPU 近似密度、地上・雲中・雲上・高速視点の撮影
- [ ] 単一材質内の複数雲層。雲上から見た輪郭の縞、地平線の境界、時間再投影の調整。衛星画像からの入力

## Phase 4　光芒・霧

- [x] 雲影と大気、Volumetric Fog、Low の Light Shaft、視程換算、局所霧
- [ ] 地形と森林での光芒の強さの調整。実景に対する視程の校正

## Phase 5　風・降水

- [x] 高度別の風、突風、乱流、局所風、上昇・下降流、GPU Niagara 雨雪、カメラ速度による補正
- [x] 上方トレース、球形の遮蔽領域、Niagara Collision、遠景の雨脚、着弾・跳ね返り・雨による霞
- [ ] 上空からの遮蔽マップと距離場を併用した部分遮蔽。橋とトンネルの境界テスト。独立した飛沫ミスト。雨量連動の粒径・透明度と線長

## Phase 6　地表・水滴

- [x] MPC、5 個の Material Function、積算・蒸発・排水、簡易波紋、Compute Shader 波紋、着弾通知、レンズの流下・屈折・乾燥
- [ ] 水滴の物理的な合体。地表ごとの積算履歴と屋根下マスクの自動生成。実際の海面との合成検証

## Phase 7　雷・雪

- [x] Midpoint Displacement による分岐、地表・雲の放電、雲内発光、再発光、音速遅延。GPU 降雪、積雪、融雪、簡易着氷
- [ ] 稲妻は現状 ISM。Niagara Ribbon 化、雲間放電の水平分布、雪片の個別回転、屋根別の積雪履歴

## Phase 8　夜空・光学・音響

- [x] 月の光源、月相の近似、恒星時による星空の回転と瞬き、天の川、主虹、独自生成の音源 4 種、屋内フィルタ
- [ ] 月相・虹の画角別検証。雲ごとの天体遮蔽。フレア・暈・陽炎・オーロラ・流星・砂粒。音質の試聴と調整

## Phase 9　外部連携

- [x] 固定、プリセット、手続き生成、JSON、非同期 HTTP、シミュレーター入力、データ種別、局所 Weather Zone
- [ ] 実サービスでの確認、AMeDAS・ひまわり・GRIB2・METAR・CSV・ROS 2 向け変換、地球規模の描画座標変換

## Phase 10　エディタと検証

- [x] 時刻スライダー、プリセット遷移プレビュー、非上書き Commandlet、WeatherLab、4 件の Automation Test、撮影 15 条件、コンソールコマンド
- [x] Low から Cinematic までの 5 段階。雲と反射のサンプル、詳細ノイズ、雲影解像度、霧、雨雪の粒子予算、着弾照会、雷の分割数を調整
- [x] UE 5.5.4 Win64 のビルド、PIE、Standalone、Development パッケージ起動。結果は [Testing](Docs/Testing.md) を参照
- [ ] 品質ごとの Weather Map 解像度・影距離・霧グリッド、Weather Map・遮蔽の画面オーバーレイ。各品質の継続負荷測定
- [ ] Linux、UE 5.6 以降、Shipping、World Partition の長距離移動、Cesium 地形上での確認
