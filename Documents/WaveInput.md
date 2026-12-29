# 波浪データの入力

`TokyoStation` のアウトライナーで `CustomWater - Tokyo Bay` を選び、詳細パネルの **ウェーブ（Waves）** で変更します。エディタのリアルタイム表示を有効にしてください。永続化する場合は `OceanSimulation` サブレベルを保存します。

| 項目 | 意味 | 初期値 | 入力範囲 |
|---|---|---:|---:|
| Hs | 有義波高（m） | 1.5 | 0～30 |
| Tp | ピーク周期（秒） | 6 | 1～25 |
| Gamma | ピーク増幅係数 | 3.3 | 1～10 |
| Wave From | 波が来る方角（真北から時計回り、度） | 90 | 0～360 |

初期値は動作確認用です。90° は東から西に進む波です。Hs を 0 にすると変位がゼロになります。全水域で1つの設定を共有します。

## Blueprint から更新する

データを取得したときに CustomWater の `WaterActor` の参照から次のどちらかを呼びます。範囲外の入力は False を返し、直前の設定を維持します。データ配信元固有の欠測コードは呼び出し前に除外してください。

- **Set Sea State** はピーク周期が得られる場合に使います。`OceanSeaState` 構造体を渡します。Data Table の行型にも使えます。
- **Apply JMA Wave Report** は有義波周期を受け取ります。`HsMeters`、`SignificantPeriodSeconds`、`BearingDegrees`、`Direction Is To`、`TpOverTs`、`Gamma` を指定します。進む方角を入力する場合は Direction Is To をオンにして、来る方角に180°変換します。

[気象庁の波浪モデル解説](https://www.jma.go.jp/jma/kishou/books/nwpkaisetu/R7/1_4_2.pdf) にある有義波周期 Ts と、スペクトルのピーク周期 Tp は異なります。Ts だけでは Tp は一意に決まりません。換算根拠がある場合に限り、対象データに応じた比率を渡してください。計算は `Tp = Ts × TpOverTs` です。[波浪実況・予想図](https://www.data.jma.go.jp/waveinf/tile/jp/) の矢印は進む方向です。配信ファイルを使う際はその仕様で方角と単位を確認してください。

## Data Table 用の入力例

次の値は架空のテストデータです。周期は既に Tp に変換した値を入れます。

```csv
Name,Hs,Tp,Gamma,FromDegrees
TokyoBay_Example,1.5,6.0,3.3,90
Calm,0.0,6.0,3.3,90
```

`Get Data Table Row` の取得成功時に行を `Set Sea State` に渡します。設定変更時に Niagara を再初期化するため、毎フレームの連続補間には向きません。

Play 中は [Cesium 原点の気象と波浪](LiveWeather.md) が既定で有効です。手入力や Data Table の値を維持する場合は `Config/DefaultGame.ini` の `bSyncWaves=False` で波の自動更新を切ってください。Gamma は自動更新中も手動の設定を維持します。

## JONSWAP の実装

CustomWater の移植時に Phillips スペクトルを JONSWAP に変更しました。Niagara の `FX_OceanWater_PopulateSpectrum` と CPU の `FOceanFFTCalculator` は [OceanJonswap.ush](../Shaders/OceanJonswap.ush) の同じ関数を使います。

ピーク角周波数は 2π/Tp です。低周波側と高周波側の幅には 0.07 と 0.09 を使います。4つの FFT の波数帯を分け、合計分散が (Hs/4)² になるように正規化します。

Niagara の既存の `User.Amplitude` は、正規化スケール、ピーク角周波数、Gamma、波の来る方角（ラジアン）の順に値を渡すために使用します。手動設定はゾーンで行ってください。Hs は4つの変位グリッド上の統計値で、個々の波の高さや描画後の頂点の高さとは異なります。
