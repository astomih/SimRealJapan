# TokyoStation のデータ出典

[TokyoStation.umap](TokyoStation.umap) の建物は、国土交通省 [Project PLATEAU](https://www.mlit.go.jp/plateau/) の [東京都千代田区 3D都市モデル（建築物、テクスチャ付き）](https://plateau.geospatial.jp/main/data/3d-tiles/bldg/13100_tokyo/13101_chiyoda-ku/texture/tileset.json) です。

`PLATEAU - Chiyoda Buildings` が [Cesium for Unreal v2.28.0](https://github.com/CesiumGS/cesium-unreal/releases/tag/v2.28.0) で 3D Tiles を読み込みます。マップに保存された座標原点は東京駅付近（東経139.767125度、北緯35.681236度、楕円体高36 m）です。Play 開始時は既定で千代田区役所付近に原点を移し、[地域選択と同じ配信データ](../../Documents/Municipalities.md#連動と出典)で地形・航空写真・千代田区の建物を表示します。

- [海面シミュレーションの出典](../Water/SOURCES.md)
- [陸地と水域の出典](../Water/Tokyo/SOURCES.md)
- [気象庁・Open-Meteo・ECMWFの気象と波浪データ、更新設定](../../Documents/LiveWeather.md)
- [Cesium 3D Tiles の柱体クリップの設定と出典](../../Documents/CesiumClip.md)
- [市区町村の選択方法と PLATEAU 地形・建物、地理院タイルの出典](../../Documents/Municipalities.md)
