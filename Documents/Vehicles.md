# 日本の乗り物

[外観一覧](../Art/Vehicles/Preview/Fleet.png) · [可動部の動画（8秒）](../Art/Vehicles/Preview/Motion.mp4)

## ゲームパッドで操縦する

[選択画面](../Art/Vehicles/Preview/RideMenu.png) · [軽ワゴン](../Art/Vehicles/Preview/RideKei.png) · [電車](../Art/Vehicles/Preview/RideTrain.png) · [フェリー](../Art/Vehicles/Preview/RideFerry.png) · [旅客機](../Art/Vehicles/Preview/RideJet.png)

`TokyoStation` を Play し、**Y / Tab** で乗り物の一覧を開き、左右で選びます。起動直後の千代田区でも、[市区町村を選んだ後](Municipalities.md)でも、**A / Enter** で上空から開始地点を選ぶ画面に進みます。地点と向きを決め、もう一度 **A / Enter** で出発します。

### 開始地点を選ぶ

[地域移動後の乗り物選択](../Art/Vehicles/Preview/StartMenu.png) · [開始地点と環状線のプレビュー](../Art/Vehicles/Preview/StartRail.png)

千代田区では軽ワゴンと電車のカーソルは区役所の北側の道路、フェリーは東京湾、旅客機は区役所上空から始まります。どの乗り物も地点を変更できます。

地図の上が北です。中央の矢印の先に向かって出発します。矢印がオレンジ色のときは画面下の案内を確認してください。

| 操作 | コントローラー | キーボード |
|---|---|---|
| 開始地点を動かす | 左スティック | W A S D |
| 向きを変える | 右スティック左右 | Q / E |
| 拡大・縮小 | RT / LT | ↑ / ↓ |
| 電車の線路・旅客機の高さを調整 | 十字キー上下 | Page Up / Page Down |
| 出発・選択画面へ戻る | A / B | Enter / Backspace |

- 軽ワゴンは開けた道路を選んでください。読み込んだ地形の高さに合わせて走ります。
- 電車はプレビューどおりに水平な環状線を生成します。地形や建物を避けるには、線路の高さを2 m単位で調整します。
- フェリーは広い水面を選んでください。船首・船尾の高低差を確認し、選択地点の地形の上に[船の周囲だけの水面](../Art/Vehicles/local_water.py)を表示します。航空写真から水域を自動判定する機能はありません。
- 旅客機は地形からの高さを100 m単位で調整できます。

操縦中に **X / R** で今回の開始位置と方向に戻ります。地点はプレイ中の一時設定です。

### 操縦

| 操作 | XInput | キーボード |
|---|---|---|
| 選択画面を開く・閉じる | Y / メニュー | Tab |
| 乗り物を選んで決定 | 十字キー左右または左スティック左右 → A | ← → と Enter |
| キャンセル・操縦から自由視点へ戻る | B | Backspace |
| 出発地点に戻す | X | R |
| 加速・減速 | RT・LT | W・S |
| 停止中に前進と後退を切り替える（旅客機を除く） | A | Enter |
| 車・船の操舵、旅客機のロール | 左スティック左右 | A・D |
| 機首を上げる・下げる | 左スティックを手前・奥へ | K・I |
| 旅客機のヨー | LB・RB | Q・E |
| 軽ワゴンのカメラ切り替え | RB（R1） | C |
| 視点回転・正面に戻す | 右スティック・右スティック押し込み | 矢印キー・Home |

軽ワゴンでは **R1 / RB / C** を押すたびに、**追従 → 運転席 → ボンネット → バンパー → 追従** と切り替わります。右上がりの坂やカーブでは、車載カメラも車体と一緒に傾きます。追従カメラは水平線を保ちます。カメラの切り替え時には正面に戻り、出発地点にリセットしても選んだ視点は維持されます。乗り物を選び直すと追従から始まります。

軽ワゴンの車体は [Chaos の剛体](../Source/SimRealJapan/CarChassis.cpp) で、四輪の接地点にばねとダンパー、駆動・制動力、タイヤの横方向の力を加えています。前後の勾配と左右の高低差に応じて姿勢が変わり、上りでは減速、下りでは加速する方向に重力が働きます。坂道での停車中は **LT / S** でブレーキをかけてください。メニュー中は物理を一時停止します。

坂道を試すには起伏のある地形で開始地点を選んでください。Cesium の地形を路面とするため、航空写真上の道路や高架橋と高さが一致しない場合があります。いずれかの車輪下で地形を取得できない場合は車を停止します。

従来の試走コースはコンソールで `TokyoTestCourse` を実行すると利用できます。このモードでは **A / Enter** で既定の地点から出発し、**X / P** で地点を指定できます。既定の地点では東京駅の東側に試走用の周回道路と線路を一時生成します。フェリーと旅客機の既定の開始地点は東京湾です。

電車は前後の台車に沿って走行します。実在の道路網や鉄道の運行経路は使いません。飛行中はスティックを離すと水平姿勢に戻り、低速では揚力が減ります。姿勢、慣性、抵抗は簡略化した運動モデルです。建物との衝突、破損、座礁や墜落の再現はありません。

### フェリーの浮力

[Blender 用の凸包生成スクリプト](../Art/Vehicles/bake_hull.py) は、`Ferry.blend` の船殻と球状船首から凸包を計算します。舵、上部構造、スクリューは含めません。船体形状を編集した場合は次のコマンドで [FerryHull.inl](../Source/SimRealJapan/FerryHull.inl) を再生成して、UE を再ビルドします。

```powershell
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' -b --factory-startup --python-exit-code 1 -P ./Art/Vehicles/bake_hull.py
```

実行時は [FerryBuoyancy.cpp](../Source/SimRealJapan/FerryBuoyancy.cpp) が凸包内部を四面体に分割します。各頂点で CustomWater の FFT 変位から波面までの深さを求め、四面体内で線形補間した水面より下の体積と一次モーメントを積算します。水没体積を V、海水密度を 1,025 kg/m³、重力加速度を 9.81 m/s² として、アルキメデスの原理による上向きの力 ρgV を浮心に作用させます。[運動計算](../Source/SimRealJapan/VehicleDynamics.cpp) では重力との差で上下動を、重心から浮心までの水平距離と浮力でピッチ・ロールを更新します。画面左上に排水体積と浮力を表示します。

実測の船体諸元がないため、質量は静水でモデルの喫水線に釣り合う値（排水体積 約1,202 m³、約1,232 t）に設定しています。重心の水平位置はそのときの浮心に合わせ、高さは設計喫水線の上 1.25 m と仮定しています。慣性半径、減衰、推力は操縦用の近似値です。凸包で埋まる船体のくぼみや砕波、浸水、転覆は扱いません。

### 走行エフェクト

[UE5.5 での動作動画](../Art/Vehicles/Preview/TravelFX.mp4) · [航跡のスクリーンショット](../Art/Vehicles/Preview/FerryWake.png)

セレクターで操縦する機体と、レベルに配置した `BP_*` で動作します。「詳細」→ `Effects` → `Travel Effects` で個別に切り替えられます。停止後は残った煙や軌跡が時間経過で消えます。テレポート時は `Reset Travel` で履歴をクリアしてください。

| 乗り物 | エフェクト |
|---|---|
| 軽ワゴン | 後輪のタイヤ痕、砂ぼこり、排気。急操舵やブレーキでタイヤ痕が濃くなります。 |
| 通勤電車 | 進行方向後方の車輪から舞う粉じんと、強い制動時の火花。 |
| フェリー | 海面に沿う白波と航跡、飛沫、煙突からの排気。 |
| 旅客機 | 翼端の渦とエンジン後方の薄い噴流、接地時のブレーキで出るタイヤ煙。 |

[煙・軌跡の描画](../Source/SimRealJapan/VehicleTrails.cpp) は移動量から発生位置を補間し、気象データがあれば風向・風速で煙を流します。粒子は視覚表現で、排出量や凝結条件を計算するものではありません。

[海面の泡](../Source/SimRealJapan/FerryWake.cpp) は浮力用の凸包の外面と CustomWater の波面の交線から生成します。船の周囲 256 m 四方を 1,024 × 1,024 のレンダーターゲットに最大 30 Hz で描き、`M_CustomWater_Tokyo` の `HullWake` と `WakeRegion` に渡します。船首波とスクリューの後流はワールド座標で広がりながら減衰します。海面の変位や浮力計算には影響しません。マテリアルは操縦中の1隻を想定しています。

[ride_materials.py](../Art/Vehicles/ride_materials.py) を UE5.5 の PythonScriptPlugin で実行すると、粒子マテリアルと海面の泡のシェーダーを再生成できます。

## 個別に配置する

UE5.5 のコンテンツブラウザで `/Game/Vehicles` を開き、動かしたい `BP_*` をレベルにドラッグします。スケール 1 で実寸、前方は +X、上方は +Z です。静止した背景には従来の一体型メッシュ `SM_*` も使えます。一覧画像では比較しやすいように表示倍率を個別に変えています。

| Blueprint | モデル | 全長の目安 | Z=0 の位置 | 回転する部品 |
|---|---|---:|---|---|
| BP_Kei | [丸目の軽ハイトワゴン](../Art/Vehicles/Kei.blend) | 3.47 m | タイヤ接地面 | タイヤ4本 |
| BP_Train | [緑帯の通勤電車・両運転台1両](../Art/Vehicles/Train.blend) | 20.73 m | レール上面 | 車軸4本と左右の車輪 |
| BP_Ferry | [離島航路のフェリー「あさなぎ」](../Art/Vehicles/Ferry.blend) | 52.19 m | 喫水線 | 左右逆回転のスクリュー2基とレーダー |
| BP_Jet | [ひので航空の双発旅客機・脚下げ状態](../Art/Vehicles/Jet.blend) | 37.51 m | タイヤ接地面 | タイヤ6本とファン2基 |

### 個別配置した Blueprint を動かす

1. 配置したアクターの「詳細」→ `Motion` で `Cruise Speed (km/h)` を 10 にして Play すると、前方に直進します。負の値で後退し、初期値の 0 で自走を止めます。
2. 別の Blueprint やシーケンサーで動かす場合は、速度を 0 にしてゲーム中にアクター自体を動かしてください。前後方向の実移動量と各車輪の外周から回転角を求めます。横移動では回りません。テレポート直後は `Reset Travel` で移動量の基準を更新してください。
3. 飛行時には `Wheels On Ground` をオフにするとタイヤだけ停止します。`Engine Speed Scale` はファンとレーダーの回転倍率です。停車中も回転し、0 で止まります。スクリューは移動 2.32 m あたり1回転の演出です。

[MovingVehicle](../Source/SimRealJapan/MovingVehicle.cpp) が `Parts` 内のメッシュを各回転中心で動かします。個別に配置したものは外観用で、セレクターから操縦する機体の運動計算は適用されません。Cesium の道路や航路に沿った移動は別途制御してください。

塗装や窓の色は `Materials/MI_*` の Paint、Metallic、Roughness で調整できます。1台だけ変える場合はインスタンスを複製して使います。軽ワゴンの窓は透過し、簡易内装が見えます。Blender の照明・シェーダーと UE の実時間描画では反射や質感が異なります。

## Blender で編集する

Blender 4.5 LTS の各ファイルを開き、タイムラインを再生すると、可動部がその場で4秒間ループします（30 fps、1～120フレーム）。`assembly` 内の各可動メッシュは回転軸に原点を置いています。機体の文字と行先表示もメッシュです。

[build.py](../Art/Vehicles/build.py) は同名の blend・FBX・画像と部品の設定を上書きします。手作業の変更は別名で保存してください。形状と塗装は同じフォルダの車種別 Python ファイルで定義し、文字生成には Windows の BIZ UDゴシック Bold と Arial Bold を使っています。

プロジェクト直下で軽ワゴンだけを生成する PowerShell の例です。車種名を省くと全4種類を生成します。

```powershell
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' -b --factory-startup --python-exit-code 1 -P ./Art/Vehicles/build.py -- Kei
```

[FBX](../Art/Vehicles/FBX) は静止形状です。[motion.py](../Art/Vehicles/motion.py) が一体型、固定部分、原点に戻した回転部品、軸設定の JSON を出力します。UE のプロジェクトモジュールをビルド後、[import_ue.py](../Art/Vehicles/import_ue.py) を UE5.5 の PythonScriptPlugin で実行すると、全4種のメッシュ、マテリアル、Blueprint の部品設定を更新します。既存設定も上書きされます。

[lineup.py](../Art/Vehicles/lineup.py) は外観一覧を描画し、[motion_preview.py](../Art/Vehicles/motion_preview.py) は動画用の連番画像を出力します。スタジオ照明には Blender 同梱の `city.exr`（[Portland Landing Pad](https://polyhaven.com/a/portland_landing_pad)、Greg Zaal / Poly Haven、CC0）を使用しています。

### 乗り物選択画面の画像を更新する

1. Blender で [render_selector.py](../Art/Vehicles/render_selector.py) を実行します。4車種の `.blend` を順に開き、黒い床で撮影した PNG を [Art/Vehicles/Selector](../Art/Vehicles/Selector/) に出力します。元のシーンは上書きしません。
2. UE 5.5 の PythonScriptPlugin で [import_selector.py](../Art/Vehicles/import_selector.py) を実行し、[選択画面用のテクスチャ](../Content/Vehicles/Selector/) を更新します。画面の配色とレイアウトは [RideHUD.cpp](../Source/SimRealJapan/RideHUD.cpp) で設定しています。
