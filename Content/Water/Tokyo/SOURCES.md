# 東京湾の陸地と水域の出典

[TokyoLand](TokyoLand.uasset)、[T_TokyoWaterMask](T_TokyoWaterMask.uasset)、旧水面メッシュ [TokyoWater](TokyoWater.uasset) は [OpenFreeMap](https://openfreemap.org/) のベクトルタイルから作成しました。

CustomWater では同じ水域ポリゴンを 8192 × 8192 のマスクに変換し、[M_CustomWater_Tokyo](M_CustomWater_Tokyo.uasset) の不透明マスクに使います。旧水面メッシュはレベルに配置していません。

© [OpenMapTiles](https://openmaptiles.org/) · © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)（ODbL）

配信版 `20261220_080001_pt` のズーム13の `water` レイヤーから、`ocean`、`river`、`lake`、`pond` を結合しました。プールは除外しています。東京駅を原点とする局所座標に投影し、水域と残りの陸地をそれぞれ三角形に分割しました。

範囲は原点から西8 km、東10 km、北5 km、南12.5 kmです。標高と水深は反映していません。
