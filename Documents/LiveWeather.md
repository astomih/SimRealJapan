# Cesium 原点の気象と波浪

[TokyoStation](../Content/Maps/TokyoStation.umap) で **Play** を押すと、`LiveWeatherSubsystem` が CesiumGeoreference の Origin Longitude・Latitude を読み取り、気象と海況を非同期で取得します。カメラの移動や原点の高さは取得地点に影響しません。編集時のレベルには取得した値を保存しません。

## 設定と確認

[Config/DefaultGame.ini](../Config/DefaultGame.ini) の `[/Script/SimRealJapan.LiveWeatherSubsystem]` を変更してエディタを再起動します。

| 設定 | 既定値 | 動作 |
|---|---|---|
| `bEnabled` | `True` | `False` で気象・波浪の通信と反映を両方停止 |
| `bSyncWaves` | `True` | `False` で波だけを[手動設定](WaveInput.md)に戻す |
| `RefreshSeconds` | `600` | 更新間隔（秒）。最低300秒 |

原点から1 km以上離れると旧地点の通信を中止して初期設定に戻し、新しい地点を取得します。連続移動時のリクエスト間隔は最低30秒です。原点変更だけで地形や水域マスクが別の地域に切り替わることはありません。

Output Log を `LogLiveWeather` で絞ると原点、観測所、気象値、海域の格子座標と時刻が表示されます。`CustomWater JONSWAP` で海面への反映を確認できます。Blueprint では `Live Weather Subsystem` の `Weather` と `Waves` を参照します。各 `Valid` は取得済みかどうかを示します。鮮度は UTC の `Observation UTC`（アメダス）と `Model UTC`（モデル）で確認してください。

## データの選び方と描画

- 気温、風向、風速、降水量は、50 km以内で必要な値の品質フラグがすべて0の最寄りのアメダス観測所から取得します。降水強度の目安として直近10分の積算値を6倍し、欠測時は1時間積算値を使います。
- 雲量・昼夜・天気コードには Open-Meteo の現在値を使います。日本付近では気象庁モデルを指定します。アメダスが使えない場合は気温、風、降水量もモデル値を使います。アメダスだけ取得できた場合、昼間は日本時間6〜18時、雲量は降水の有無に応じて100%または0%と仮定します。
- 雲量でボリュメトリッククラウドと照明を変え、霧の天気コードや降水強度でかすみを調整します。昼夜は照明と露出・色調で表現します。降水があるときは気温が1℃以下、または雪の天気コードなら雪、それ以外は雨を表示します。風は雲と降水の動きに使います。[雨雪用マテリアル](../Content/Weather/M_Precipitation.uasset) はカメラ付近でフェードします。屋根の遮蔽や積雪は扱いません。
- 海況は ECMWF WAM（約9 km格子）のモデル値です。海側の格子を優先し、欠測時は約50 km先の8方向を一括照会し、80 km以内の有効な候補から最も近いものを選びます。港内や沿岸の局所的な波には誤差があります。
- `wave_height` を Hs（m）、`wave_peak_period` を Tp（秒）、`wave_direction` を真北から時計回りの波の来る方角（度）として CustomWater に渡します。Gamma は維持し、平均周期による補完はしません。
- 取得時に90分より古い値、15分を超えて未来の値、範囲外の値は採用しません。同一地点での通信失敗時には直前の有効値を維持します。初回取得前はレベルに保存された設定を使います。実行PCの時計を合わせてください。

## データ出典と通信先

本プロジェクトは以下の情報を加工して表示します。Open-Meteo へは原点の緯度・経度を小数点以下4桁で送信します。気象庁からは全国分のデータを取得し、端末内で観測所を選びます。

- 気象庁 [アメダス](https://www.jma.go.jp/bosai/amedas/)・[観測項目の解説](https://www.jma.go.jp/jma/kishou/know/amedas/kaisetsu.html)・[観測所一覧](https://www.jma.go.jp/bosai/amedas/const/amedastable.json)・[最新時刻](https://www.jma.go.jp/bosai/amedas/data/latest_time.txt)。防災情報サイトの表示用 JSON は形式や配信先が変わる場合があります。
- 気象庁ほかの気象モデルを [Open-Meteo Weather Forecast API](https://open-meteo.com/en/docs) 経由で取得。
- [ECMWF](https://www.ecmwf.int/) の波浪モデルを [Open-Meteo Marine Weather API](https://open-meteo.com/en/docs/marine-weather-api) 経由で取得。

既定の接続先は [Open-Meteo の非商用無料API](https://open-meteo.com/en/terms) です。公開・配布時には [出典表示とライセンス](https://open-meteo.com/en/licence) を確認してください。
