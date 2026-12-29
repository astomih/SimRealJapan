# DynamicWeather

Unreal Engine 5.5 向けの独立した C++ 天候プラグインです。1 体の Actor から太陽と月、大気、体積雲、雨雪、霧、雷、音、地表の濡れを制御します。実測気象の取り込みは任意です。Win64 の UE 5.5.4 で検証しています。

![WeatherLab での昼の空](Docs/Images/DWDay.png)

## 最初の起動

1. C++ プロジェクトの `Plugins/DynamicWeather` にこのフォルダを置きます。付属の Content と Shaders も必要です。
2. Unreal Editor の Plugins で **Dynamic Weather** を有効にして再起動し、プロジェクトの Editor ターゲットをビルドします。依存プラグインは UE 標準の Sun Position Calculator と Niagara です。このリポジトリでは既存設定を維持するため既定で無効です。
3. Content Browser でプラグインコンテンツを表示し、`/DynamicWeather/Maps/WeatherLab` を開いて Play します。新規レベルでは空のレベルの原点に **Dynamic Weather Actor** を 1 つ置きます。既設のライトや霧を使う場合は Existing の参照を割り当てます。重複する Volumetric Cloud は避けてください。
4. Details の General で Initial Preset に `WP_PartlyCloudy` や `WP_Rain` を選択します。未指定時は Initial State が有効です。Time コンポーネントで UTC と緯度・経度、時差を設定できます。既定は東京付近の UTC+9 です。
5. リアルタイムビューポートで現地時刻スライダーを動かします。Preview をオンにすると時計と移流が進みます。遷移ボタンは Initial State から選択中の Initial Preset へ補間します。初回はシェーダーの準備を待ってください。
6. Package 時には Project Settings の Packaging で **Additional Asset Directories to Cook** に `/DynamicWeather` を含めてください。文字列でロードするプリセット、音源、Niagara などを含めるためです。サンプルを起動する場合は WeatherLab も Maps to Cook に含めます。

## 操作例

Blueprint で **Get World Subsystem → Dynamic Weather Subsystem → Get Weather Actor** を取得し、Set Weather Preset に `WP_Rain` と 15 秒を渡すと、雲・風・視程・降雨が順に変化します。Duration が負ならプリセットの遷移時間、0 なら即時です。遷移途中の変更はその時点の値から始まります。

| 目的 | 主な Blueprint / C++ API |
| --- | --- |
| 天候を設定 | SetWeatherPreset、SetWeatherState、SetCloudCoverage、SetRainRate、SetWindVelocity、SetVisibility、SetTemperature |
| 時刻・位置 | SetTimeOfDay、SetDateTime、SetTimeScale、SetLocation、PauseWeather、ResumeWeather、SetRandomSeed |
| 空間照会 | GetWeatherState、GetWeatherAtLocation、GetWindVelocityAtLocation、GetCloudDensityAtLocation、GetPrecipitationAtLocation、GetTemperatureAtLocation、IsInsideCloud、IsLocationSheltered |
| 雷・着弾 | TriggerLightning、OnLightningStrike、OnRainImpact |
| 変化を購読 | OnWeatherChanged、OnWeatherTransitionStarted / Completed、OnTimeChanged、OnSunrise / Sunset、OnRainStarted / Stopped、OnWindChanged |

開発ビルドではコンソールからも操作できます。

```text
dw.weather time 17.5
dw.weather preset Thunderstorm 20
dw.weather visibility 1200
dw.weather wind 5 -3 0
dw.weather debug 1
dw.weather overlay 1
dw.weather overlay 2
dw.weather overlay 0
```

15 種の WP_ アセットは編集可能です。晴天から雷雨、雪、吹雪、濃霧、砂嵐まで含みます。Sandstorm は霞、視程、強風の設定です。砂粒の専用描画は未実装です。

## 0.2 の操作

- **雲を二層にする**　Cloud の Upper Coverage を 0.55 にします。上層は既定で高度 8,200 m から厚さ 1,100 m の巻雲です。0 で無効になります。WeatherLab の Between は高度 5,100 m から両層を見た例です。
- **雨宿りを試す**　High 以上で HeavyRain を選び、レベル原点から右手の屋根、または後方の高架・トンネルに入ります。屋根下と開けた路面で雨雪や反射を比較できます。地面に使う材質とタグの設定は [地表への追加](Docs/MaterialDesign.md#地表への追加) を参照してください。
- **分布を見る**　プレイ中の Overlay は 1 が Weather Map、2 が遮蔽深度、0 が非表示です。右上の図は右が +X、下が +Y。遮蔽図では視点より高い面が橙、低い面が青です。遮蔽キャプチャが無効なら茶色になります。
- **雷を落とす**　Trigger Lightning にワールド座標を cm で渡します。雲底より高い終点では横に広がる雲間放電になります。Lightning の Use Ribbons で Niagara Ribbon とメッシュ表示を切り替えられます。

## 応用と制限

- **Weather Zone** は任意の場所に追加する球形の領域です。Visibility M を正にすると局所霧が有効になり、Height Fraction で地表霧の割合を変えられます。Wind Offset MPS、Temperature Offset C、Block Precipitation はプレイ中の座標照会にも反映されます。Blueprint で変更した場合は Refresh Zone を呼びます。
- **Weather Feed** でファイル、HTTP、外部シミュレーターと接続できます。気象庁と Cesium 固有の変換は呼び出し側で行います。[入力例とデータ経路](Docs/Architecture.md) を参照してください。
- 地面には同梱の Material Function、海面には着弾イベントと Ripple Height を利用できます。既存マテリアルへの接続は任意です。[接続手順](Docs/MaterialDesign.md) を参照してください。
- 降水演出は第 1 カメラ基準です。部分遮蔽はカメラ周辺のみ有効です。雲上から遠景を見ると繰り返しや境界が見える場合があります。未完了項目は [TASKS](TASKS.md) にまとめています。

[アーキテクチャ](Docs/Architecture.md) ・ [開発計画](Docs/ImplementationPlan.md) ・ [モデルと単位](Docs/WeatherModel.md) ・ [マテリアル](Docs/MaterialDesign.md) ・ [検証と再生成](Docs/Testing.md)

## ライセンス

独自コードには [zlib ライセンス](LICENSE) を適用します。[原文](https://opensource.org/license/zlib) を参照してください。UE のコード、標準モジュール、標準マテリアルやメッシュへの参照には [Unreal Engine のライセンス](https://www.unrealengine.com/eula/unreal) が適用されます。プラグインに Engine のソースや第三者の天候アセットは同梱していません。ノイズ、光学効果、環境音は本リポジトリの生成処理で作成しています。
