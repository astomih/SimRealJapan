# 水面の出典と構成

初期の海面サンプル `OceanSample.zip` は、Unreal Engine コミュニティの [Community Tutorial: Ocean Simulation（投稿 #100）](https://forums.unrealengine.com/t/community-tutorial-ocean-simulation/845453/100) で紹介されたものです。

## CustomWater

海面の描画には Bjørn Troldahl 氏の [Unreal-iFFT-Ocean-Simulation に含まれる CustomWater](https://github.com/BjoernTroldahl/Unreal-iFFT-Ocean-Simulation/tree/1bc517a55ecb66aff9803ff64ec5ace406fe249f/Plugins/CustomWater) を UE 5.5 に移植して使用しています。[プラグイン本体](../../Plugins/CustomWater/) に [MIT ライセンス](../../Plugins/CustomWater/LICENSE) を同梱しています。

[OceanSimulation.umap](../Maps/OceanSimulation.umap) の `CustomWater - Tokyo Bay` はプラグインの `WaterActor` です。カメラに応じて分割密度を変える水面メッシュに [M_CustomWater_Tokyo](Tokyo/M_CustomWater_Tokyo.uasset) を適用し、[水域マスク](Tokyo/T_TokyoWaterMask.uasset) で陸地を除外します。

東京湾の形状に使用した地図データは [Tokyo/SOURCES.md](Tokyo/SOURCES.md) に記載しています。

波の設定方法と移植後のスペクトルについては [波浪データの入力](../../Documents/WaveInput.md) を参照してください。
