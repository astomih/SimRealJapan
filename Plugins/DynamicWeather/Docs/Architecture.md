# 構成と拡張

## モジュール

| モジュール | 担当 |
| --- | --- |
| DynamicWeather | Actor、World Subsystem、天候モデル、入力、空と地表、Niagara、音響 |
| DynamicWeatherShaders | PostConfigInit でシェーダーディレクトリを登録し、波紋用の RDG Compute Pass を実行 |
| DynamicWeatherEditor | Details 拡張、DWGenerate Commandlet、マテリアルとテクスチャ、Niagara、プリセット、音源、マップ生成 |

標準の SunPosition と Niagara を利用する。Cesium、CustomWater、SimRealJapan、外部サービス、第三者製の天候アセットへの依存はない。UE 固有のアセット API は Editor 側で使用し、ランタイムでは生成済みアセットを読む。

## World と更新

1. ADynamicWeatherActor が構築時に InitialPreset または InitialState を読み、時刻とライティングを反映する。BeginPlay で World ごとの UDynamicWeatherSubsystem に登録する。EndPlay で登録を外す。
2. 1 World に 1 Actor を想定する。複数登録時の取得対象は最後の Actor。World Partition の空間ロードを既定で無効にしている。既設の太陽、大気、環境光、霧を利用する場合は Existing の各参照を設定し、対象を Movable にする。初めて制御する時点で対象の値を記録し、参照切り替え時の RefreshWeather、EndPlay、Destroyed で有効な参照先に戻す。管理中の手動変更は復元対象外。記録はメモリ上のみであり、エディタで保存した変更を再起動後に取り消すものではない。
3. Actor が 7 個の独自コンポーネントをまとめて既定 30 Hz で更新する。Time が時刻・天体、Cloud が移流と密度、Wind が風速場、Precipitation が遮蔽と波紋、Lightning が乱数と発光、Environment が積算と霧、Audio がミックスと音の遅延を担当する。
4. MID は雲と画面効果に、World 別の MPC は地表に使う。GPU 粒子、地表着弾とカメラ効果は第 1 プレイヤー基準。複数視点の個別描画、ネットワーク同期は未対応。位置照会はプレイヤーに依存しない。

## 気象データ

既存のシミュレーターからは World Subsystem の SubmitWeather に State、Source、遷移秒数を渡す。観測・予報・補間・手続き生成を Source で区別する。ポーリング側は Actor の Provider に IWeatherProvider 実装を指定する。SampleWeather が false のときは前の状態を継続する。

付属の Weather Feed Actor を置き Provider に割り当てる場合は Input で切り替える。

| Input | 動作 |
| --- | --- |
| Fixed / Preset | Baseline または Preset の State |
| Procedural | 緯度・経度、UTC、Seed による連続ノイズ |
| JsonFile | File Or URL に指定したローカルファイルを Poll Seconds ごとに読み込む。少量の信頼できる JSON 用 |
| Http | {lat} と {lon} を展開して GET。通信完了後の次のポーリングで反映。接続先の指定が必要 |
| Simulator | SubmitWeather または SubmitJson で受け取った最新の未読値を消費 |

JSON は FWeatherState と同じキーを使う。省略時は Baseline を継承する。単位は [天候モデル](WeatherModel.md) を参照。

```json
{
  "CloudCoverage": 0.83,
  "RainRateMMPerHour": 5.4,
  "WindVelocityMPS": { "X": 2, "Y": 4, "Z": 0 },
  "TemperatureC": 13,
  "RelativeHumidity": 0.9,
  "VisibilityM": 4500
}
```

HTTP は明示的に選択した場合だけ開始する。リクエストを重複させず EndPlay 時にデリゲートを解除して中止する。失敗は Last Error で確認できる。気象庁や METAR の独自書式を直接解釈するアダプターは含まない。IWeatherCoordinates の ToWeatherMeters はワールド座標 cm を局所座標 m に変換する。専用の地球座標変換を組み込む場合は CPU 照会に用いる局所軸と描画側の原点を合わせる。
