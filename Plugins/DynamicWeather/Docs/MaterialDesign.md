# マテリアルと描画

## 雲

[UE の Volumetric Cloud](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-cloud-component-in-unreal-engine) に独自の M_DWCloud を設定する。Volume ドメインの Albedo、Extinction、Emissive Color と Volumetric Advanced Material Output を使う。Conservative Density で高度や雲量の範囲外を除外し、レイマーチと散乱は UE に任せる。設計参考は [Guerrilla の公開講演](https://www.guerrilla-games.com/read/the-real-time-volumetric-cloudscapes-of-horizon-zero-dawn)。

| アセット | 解像度 | 内容 |
| --- | --- | --- |
| T_CloudBaseNoise | 128³ | Perlin の fBm と Worley の合成、複数周波数の Worley |
| T_CloudDetailNoise | 32³ | 侵食用 Worley 3 周波数 |
| T_CloudCurlNoise | 128² | 周期ノイズの差分による XY 歪み |
| T_CloudHeightProfile | 256² | 8 雲種の高度プロファイル |
| T_WeatherMap | 1024² | R 雲量、G 雲種補正、B 降水、A 層厚 |
| DA_Field | 同じ配列 | CPU の補間照会用。GPU から読み戻さない |

Weather Map の一辺は Map Extent M。原点を基準に周期配置し、シードによるオフセットと積分した移流を適用する。雲底・厚さは状態、水平スケール・侵食・吸収は雲種で決まる。ベースノイズの低周波成分でサンプリング座標を曲げ、XY を回転した別周波数のノイズを重ねる。MixA と MixB で 8 種を連続混合する。Upper Coverage を上げると同じ Volume 内に独立移流する巻雲を追加する。Conservative Density は層間をスキップする。Low、Medium、High 以上の Weather Map はそれぞれ 256²、512²、1024² 相当のミップを読む。CPU は常に原画像を使用する。High 以上で雨量に応じてレイマーチ範囲を地表まで拡張し、降水域にだけ風で傾く雨脚を加える。CPU は球面上の高さと周期的な 2D・3D 補間を使用する。GPU のミップ選択、遠距離の省略、雲影と時間再投影は含まない。雲密度の数値は 0〜1 であり、消散係数やピクセルの不透明度とは異なる。

## 地表への追加

既存のマテリアルは変更しない。以下の関数を必要な地表マテリアルに接続する。共通入力 Up はワールド法線の Z 成分、Height は局所の高さ 0〜1、Exposure は雨雪の当たりやすさ 0〜1。屋内では Exposure に 0 を渡す。M_DWGround は MPC の積算値に上空から取得した遮蔽マスクを乗算する。屋根を移動した後の各地点の乾燥履歴は保持しない。

### 遮蔽マップの使い方

1. High 以上で Precipitation の Capture Shelter をオンにする。雨雪・積算・遮蔽表示のいずれかが有効な間、視点の上空 Check Height M から一辺 3 × Radius M の範囲を正射影で撮る。R32F の辺長は High 256、Epic 512、Cinematic 1024。視点がほぼ静止していれば Shelter Refresh Seconds ごとに更新する。既定は 1 秒。大きな移動時は即時再取得する。
2. AStaticMeshActor の Static Mesh **コンポーネントタグ**に `WeatherSurface` を追加し、スロット 0 に M_DWGround または同じパラメータを持つ材質を割り当てる。BeginPlay で MID に接続する。後からロードするメッシュや別スロットには Blueprint の Bind Shelter Material で MID を明示的に登録する。
3. 独自材質では Texture Object Parameter の RoofDepth と Vector Parameter の RoofGrid を使う。Grid.xyz は撮影原点、Grid.w は一辺の長さで単位は cm。Absolute World Position を P とし、UV = (P.xy − Grid.xy) / Grid.w + 0.5 で深度 D をサンプルする。Exposure に 1 − smoothstep(4, 12, Grid.z − P.z − D) を接続する。範囲外、Grid.w ≤ 0 または D ≤ 0 では 1 とする。固定の室内マスクと併用する場合は両者を掛ける。
4. 開発時は `dw.weather overlay 2` で確認する。対象は上空から見た最上面で、透過面や撮影高度を超える屋根、範囲外の濡れは別途補正が必要。Low と Medium では上方トレースによるカメラ位置の降水判定を使う。

| Material Function | 出力と接続例 |
| --- | --- |
| MF_WeatherWetness | マスクを Lerp の Alpha へ。Base Color を暗く、Roughness を低くし、Clear Coat 対応材質はコートを増やす |
| MF_WeatherPuddle | 平坦で低い箇所のマスク。Roughness と水面法線の混合に使う |
| MF_WeatherRipple | 軽量な接空間法線。BlendAngleCorrectedNormals で元の法線と合成する |
| MF_WeatherSnow | 斜面と積雪に応じたマスクで色と法線を混合する |
| MF_WeatherIce | 氷の被覆マスクで粗さとコートを調節する |

Metallic は維持する。MPC_DynamicWeather の Surface は濡れ・水たまり・雪深 m・氷、Climate は雨・雪・気温・経過秒、Wind は観測点の速度。複数の Actor が同じ World に書き込む構成は避ける。

## 稲妻

NS_DWLightning は CPU Niagara の Ribbon。分岐ごとに再利用するコンポーネントに User.Points（ワールド座標の Position Array）、User.PointCount、User.Width（cm）を設定する。Spawn Burst の個数を点数に合わせ、実行インデックスで位置と RibbonLinkOrder を決める。M_DWLightning はリボン幅方向の距離で発光を減衰する。Use Ribbons が無効またはシステムが無効なら ISM を使う。

## 着弾と海面

NS_DWRain と NS_DWSnow は GPU シミュレーション。User.Rate、User.Region、User.Motion を Actor が更新する。Visibility チャンネルの上方照会によりカメラ直上の屋根を判定し、Niagara Collision と組み合わせる。High 以上では屋根の外の粒子を残し、画素単位で屋根下を隠す。降水の強さを DropStyle に渡し、雨の太さ・長さ・透明度を調整する。着弾は CPU が周辺を間引いて追跡する。OnRainImpact の位置は cm、強度は局所雨量 mm/h。個々の GPU 粒子との 1 対 1 の対応はない。

High 以上の SM5 で着弾時に 256² RG16F の 2 枚を確保する。DynamicWeather.Ripple パスは前後の高さと 4 近傍差分を用い、更新ごとに最大 16 点の衝撃を入力する。海面側で MID の Texture Parameter に Precipitation の RippleHeight を更新ごとに渡す。次の UV で R をサンプルし、隣接テクセルとの差を法線に加える。範囲外ではマスクし、ターゲット生成前は元の法線を維持する。

```
UV = (AbsoluteWorldPosition.xy - RippleCenter.xy) / (100 * RippleExtentM) + 0.5
```

周波数は Actor 更新に依存する。個別の水面高さ、海岸境界や水深は解かない。既存の海面への接続は任意。

## 空とレンズ

太陽の雲影と大気、[Volumetric Fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) を併用する。Low は雲影と体積霧を切り [Light Shafts](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-light-shafts-in-unreal-engine) に切り替える。M_DWOptics はトーンマッピング後に、シーン深度、視線方向、太陽・月方向と時計から星・銀河帯・月相・主虹を近似する。天体の遮蔽は平均雲量で近似する。レンズの雨滴は速度の異なる 3 層の膜と勾配を重ねて屈折と流下、蒸発を模擬する。合体は画面上の近似に限られる。室内に入っても付着した水滴はすぐには消えない。
