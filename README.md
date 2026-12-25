# Tokyo Station — UE 5.5

このPCでは導入済みです。別のWindows環境でGitから取得した場合は、プロジェクト直下で `./SetupCesium.ps1` を実行し、UE 5.5 用の Cesium for Unreal 2.28.0 を復元してください。公式配布の ZIP を SHA-256 で照合してから Plugins に展開します。

`SimRealJapan.uproject` を開くと `/Game/Maps/TokyoStation` が読み込まれます。ネット接続が必要です。Cesium ion のトークンは不要です。

- 出典は国土交通省 [Project PLATEAU](https://www.mlit.go.jp/plateau/) の [東京都千代田区 3D都市モデル（建築物）](https://plateau.geospatial.jp/main/data/3d-tiles/bldg/13100_tokyo/13101_chiyoda-ku/texture/tileset.json) です。
- レベル内の「PLATEAU - Chiyoda Buildings」が建物をストリーミングします。地面は表示確認用の平面です。
- CesiumGeoreference の原点は東京駅付近（東経139.767125度、北緯35.681236度、楕円体高36 m）です。
- [Cesium for Unreal v2.28.0](https://github.com/CesiumGS/cesium-unreal/releases/tag/v2.28.0) が UE 5.5 対応の最終版です。
