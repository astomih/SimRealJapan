# Cesium 3D Tiles の柱体クリップ

## 東京駅で試す

1. [TokyoStation](../Content/Maps/TokyoStation.umap) のアウトライナーで **Cesium Clip Prism - Tokyo Station** を選択します。
2. Details の **Prism → Clip Enabled** をオンにします。サンプルは東京駅を中心とする約320 m四方で、アクター位置から上に5〜20 mの部分を切り抜きます。配布時はオフです。
3. **Selection** スプラインの頂点を移動・追加・削除して平面形状を編集します。線分を右クリックして頂点を追加できます。点の高さは無視し、隣接する頂点を直線で結びます。自己交差のない凹多角形も使えます。
4. **Lower Height (m)** と **Upper Height (m)** を指定します。負の値も使用できます。リアルタイム表示のエディタでは、選択中のアクターに上下の枠を表示します。

| 設定 | 効果 |
|---|---|
| Keep Inside オフ | 柱体の内側を非表示。上下の範囲外は残す |
| Keep Inside オン | 柱体の内側だけを表示 |
| Use Ellipsoid Height オフ | アクターの原点を高さ0 mとする |
| Use Ellipsoid Height オン | 原点での楕円体高を基準に上下端を指定。海抜とは異なる |

例えば原点が楕円体高36 mなら、相対指定の5〜20 mは楕円体高指定の41〜56 mと同じです。上下端は原点の局所水平面に平行です。地球の曲率や地形に沿って曲がらないため、市街地など局所的な範囲に向いています。アクターを傾けても柱の軸はCesiumの局所的な鉛直方向です。

## 別の範囲やタイルセットで使う

**Cesium Clip Prism** を新規配置するかサンプルを複製します。通常の Cartographic Polygon と同じく、Blueprint の `Set Polygon Points` で経度・緯度・楕円体高の配列も入力できます。上記の設定は実行中にも変更できます。

各ワールドで同時に有効にできるのは4柱、各柱は3〜32頂点です。複数の Keep Inside の和集合から、切り抜き指定の柱体を引きます。有効な Keep Inside がなければ全域が表示対象です。上下が逆、頂点不足、上限超過などのときは **Clip Status** を確認してください。

対象にする Cesium3DTileset の以下の3項目を設定します。東京駅の `PLATEAU - Chiyoda Buildings` は設定済みです。同じワールドでこのマテリアルを設定した全タイルセットが柱体を共有します。

| プロパティ | マテリアル |
|---|---|
| Material | [MI_Prism](../Content/CesiumClip/MI_Prism.uasset) |
| Translucent Material | [MI_PrismTranslucent](../Content/CesiumClip/MI_PrismTranslucent.uasset) |
| Water Material | [MI_PrismWater](../Content/CesiumClip/MI_PrismWater.uasset) |

この柱体を **Cesium Polygon Raster Overlay** の Polygons にも登録すると、別途高さ制限のないマスクやタイル除外がかかります。柱体だけで使ってください。

クリップは描画用です。切断面を埋めるメッシュは作らず、衝突判定、レイトレースによる地物選択、タイルの取得範囲は変更しません。CustomWater と地面には適用しません。

## 出典・実装

[Cesium for Unreal 2.28.0](https://github.com/CesiumGS/cesium-unreal/tree/v2.28.0) の `M_CesiumBaseMaterial` と `MI_CesiumThreeOverlaysAndClipping` 系の3種類のインスタンスを複製・改変しました。[Apache License 2.0](../Content/CesiumClip/Cesium-LICENSE.txt) を同梱しています。

[CesiumClipPrism.cpp](../Source/SimRealJapan/CesiumClipPrism.cpp) がローカルの投影軸・高さ・頂点を [MPC_Prism](../Content/CesiumClip/MPC_Prism.uasset) に設定します。[M_Prism](../Content/CesiumClip/M_Prism.uasset) は [CesiumPrism.ush](../Shaders/CesiumPrism.ush) の判定結果を既存の Opacity と Opacity Mask に乗算します。
