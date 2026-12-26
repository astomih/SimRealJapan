# 水面の出典と構成

## CustomWater

海面の描画には Bjørn Troldahl 氏の [Unreal-iFFT-Ocean-Simulation に含まれる CustomWater](https://github.com/BjoernTroldahl/Unreal-iFFT-Ocean-Simulation/tree/1bc517a55ecb66aff9803ff64ec5ace406fe249f/Plugins/CustomWater) を UE 5.5 に移植して使用しています。[プラグイン本体](../../Plugins/CustomWater/) に [MIT ライセンス](../../Plugins/CustomWater/LICENSE) を同梱しています。

[OceanSimulation.umap](../Maps/OceanSimulation.umap) の `CustomWater - Tokyo Bay` はプラグインの `WaterActor` です。カメラに応じて分割密度を変える水面メッシュに [M_CustomWater_Tokyo](Tokyo/M_CustomWater_Tokyo.uasset) を適用し、[水域マスク](Tokyo/T_TokyoWaterMask.uasset) で陸地を除外します。

東京湾の形状に使用した地図データは [Tokyo/SOURCES.md](Tokyo/SOURCES.md) に記載しています。

## 移植後の波スペクトル

元の Phillips スペクトルを JONSWAP に変更しました。Niagara の `FX_OceanWater_PopulateSpectrum` と CPU の `FOceanFFTCalculator` は [OceanJonswap.ush](../../Shaders/OceanJonswap.ush) の同じ関数を使います。

ピーク角周波数は 2π/Tp です。低周波側と高周波側の幅には 0.07 と 0.09 を使います。4つの FFT の波数帯を分け、合計分散が (Hs/4)² になるように正規化します。操作方法は [波浪データの入力](WaveInput.md) を参照してください。
