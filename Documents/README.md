# SimRealJapan 操作・設定ガイド

[TokyoStation](../Content/Maps/TokyoStation.umap) を開いて **Play** を押します。**M / View** で地域を選び、**Tab / Y** で乗り物を選びます。地域を移動した後は **Enter / A** で開始地点の指定画面に進みます。

## 目的別ガイド

| やりたいこと | ガイド |
|---|---|
| 市区町村へ移動する、起動時の地域を指定する | [地域選択と PLATEAU](Municipalities.md) |
| ファイルからトークンを読み込み、Cesium ion に切り替える | [Cesium ion の接続設定](Municipalities.md#cesium-ion-を使う) |
| 開始地点を決める、乗り物を操縦する | [乗り物の操作](Vehicles.md) · [開始地点の指定](Vehicles.md#開始地点を選ぶ) |
| 乗り物をレベルに配置する、モデルを編集する | [Blueprint の配置](Vehicles.md#個別に配置する) · [Blender での編集](Vehicles.md#blender-で編集する) |
| F6 / L3 で天候・日時・波浪の同期を切り替え、設定を保存する | [Cesium 原点の気象と波浪](LiveWeather.md) |
| 波高・周期・波向を手動で設定する | [波浪データの入力と JONSWAP](WaveInput.md) |
| 高さと平面形状を指定して建物を切り抜く | [Cesium 3D Tiles の柱体クリップ](CesiumClip.md) |

## データの出典とライセンス

- [東京駅周辺の建物](../Content/Maps/SOURCES.md) · [全国の代表座標・建物・地形・航空写真](Municipalities.md#連動と出典)
- [海面シミュレーションと OceanSample](../Content/Water/SOURCES.md) · [東京湾の陸地と水域](../Content/Water/Tokyo/SOURCES.md)
- [気象と波浪のデータ提供元](LiveWeather.md#データ出典と通信先)
- [Cesium マテリアルのライセンス](../Content/CesiumClip/Cesium-LICENSE.txt) · [CustomWater のライセンス](../Plugins/CustomWater/LICENSE)
