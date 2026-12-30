# Cesium 原点の気象と波浪

[TokyoStation](../Content/Maps/TokyoStation.umap) で **Play** を押すと、`LiveWeatherSubsystem` が CesiumGeoreference の Origin Longitude・Latitude を読み取り、気象と海況を非同期で取得します。カメラの移動や原点の高さは取得地点に影響しません。編集時のレベルには取得した値を保存しません。

## 実行中の環境設定

自由視点または乗り物の操作中に **F6 / 左スティック押し込み（L3）** で開きます。設定画面を開いても天候の取得と時計は動き続けます。右側には現在の描画値とデータの時刻、左側には変更できる設定が表示されます。

| 操作 | キーボード | ゲームパッド |
|---|---|---|
| 項目選択・値変更 | ↑↓・←→ | 十字キー |
| ページ切替 | Page Up / Page Down | LB / RB |
| 実行 | Enter | A |
| 保存 | F5 | X |
| 読み込み | F9 | Y |
| 閉じる | F6 / Backspace | L3 / B |

| ページ | 操作できる項目 |
|---|---|
| 同期 | 現在地の天候、PC の現在時刻、現在地の波浪を個別に同期。取得間隔、天候の遷移時間、最新データの取得、保存・読込 |
| 手動天候 | 15 種類のプリセット、雲量、気温、雨量、降雪量、風速・風向、視程、落雷頻度 |
| 時刻・波浪 | 現地の開始日と開始時刻、時間倍率、[有義波高・ピーク周期・波向](WaveInput.md) |
| 描画 | 品質、上層の巻雲、レンズの雨滴、屋根の部分遮蔽（High 以上）、雲の密度・雲底・厚さ・侵食 |

天候を変更すると天候の自動同期だけがオフになります。波と日時も同様です。品質や巻雲の設定は天候同期中でも変更できます。**現地の天気を昼間に観察**するには、天候同期をオンのまま「現在時刻に合わせる」をオフにして開始時刻を 12:00、時間倍率を 0 にします。倍率 0 で時計と移流は止まりますが、プリセットの遷移は実時間で進みます。

## 保存先と編集方法

初回プレイで `Saved/Config/WeatherSettings.json` を作成します。変更はすぐに反映され、保存した内容が次回の起動時に読み込まれます。未保存の変更を取り消すには読み込みを実行します。保存するのは設定と手動値です。同期中は起動時に改めてデータを取得します。積雪履歴、再生中の遷移、取得済みの観測値は保存しません。

[設定ファイル例](WeatherSettings.example.json) を参考に、UTF-8 の JSON を直接編集して F9 で反映できます。全キーと型を維持してください。壊れたファイルや範囲外の値で読み込みに失敗した場合は画面に通知し、プレイ中の設定を維持します。起動時に失敗した場合は初期値を使い、ファイルは自動で上書きしません。

- `bLiveWeather` と `bLiveWaves` を両方 false にすると、この機能の外部気象・波浪通信が止まります。地図の通信は別です。定期取得は既定 600 秒、設定範囲は 300〜86400 秒。手動更新は前回の取得開始から最短 30 秒後です。
- `bRealClock` は PC の UTC と連動します。オフでは `localDate`（YYYYMMDD）と `localHour`（例 13.5 は 13:30）から開始します。現地時刻は Weather Actor のタイムゾーン設定を使用し、東京では UTC+9 です。
- `manual` は手動天候と初回取得待ちの値です。雲量・湿度は 0〜1、雨雪は mm/h、視程は m。風ベクトルは m/s で X が東、Y が南、Z が上です。画面の風向・波向は北から時計回りに測った「来る方向」です。
- JSON がない場合、初期同期設定は [DefaultGame.ini](../Config/DefaultGame.ini) の `[/Script/SimRealJapan.LiveWeatherSubsystem]` にある `bEnabled`、`bSyncWaves`、`RefreshSeconds` から取得します。保存済みの JSON が優先されます。
- Blueprint からは Live Weather Subsystem の Settings を取得し、Apply Settings、Save Settings、Load Settings、Refresh Now、Choose Preset、Settings Path を使えます。設定画面は SimRealJapan の RideController と RideHUD に実装しています。独立した DynamicWeather プラグイン自体には Cesium や外部通信への依存を追加していません。

原点から1 km以上離れると旧地点の通信を中止して初期設定に戻し、新しい地点を取得します。連続移動時のリクエスト間隔は最低30秒です。原点変更だけで地形や水域マスクが別の地域に切り替わることはありません。

Output Log を `LogLiveWeather` で絞ると原点、観測所、気象値、海域の格子座標と時刻が表示されます。`CustomWater JONSWAP` で海面への反映を確認できます。Blueprint では `Live Weather Subsystem` の `Weather` と `Waves` を参照します。各 `Valid` は取得済みかどうかを示します。鮮度は UTC の `Observation UTC`（アメダス）と `Model UTC`（モデル）で確認してください。

## データの選び方と描画

- 気温、風向、風速、降水量は、50 km以内で必要な値の品質フラグがすべて0の最寄りのアメダス観測所から取得します。降水強度の目安として直近10分の積算値を6倍し、欠測時は1時間積算値を使います。
- 雲量・昼夜・天気コードには Open-Meteo の現在値を使います。日本付近では気象庁モデルを指定します。アメダスが使えない場合は気温、風、降水量もモデル値を使います。アメダスだけ取得できた場合、昼間は日本時間6〜18時、雲量は降水の有無に応じて100%または0%と仮定します。
- TokyoStation では DynamicWeather Actor に気温、雲量、風、雨または雪を渡します。気温が 1 ℃ 以下、または雪の天気コードなら雪とします。降水時は描画用の雲量を最低 70% とし、雲底、湿度、視程、雷の頻度などを推定します。地点ごとの実際の粒子量には Weather Map と屋根の遮蔽も影響します。Actor がないレベルは従来の簡易描画を使い、日時や雲の詳細設定は適用されません。
- 海況は ECMWF WAM（約9 km格子）のモデル値です。海側の格子を優先し、欠測時は約50 km先の8方向を一括照会し、80 km以内の有効な候補から最も近いものを選びます。港内や沿岸の局所的な波には誤差があります。
- `wave_height` を Hs（m）、`wave_peak_period` を Tp（秒）、`wave_direction` を真北から時計回りの波の来る方角（度）として CustomWater に渡します。Gamma は維持し、平均周期による補完はしません。
- 取得時に90分より古い値、15分を超えて未来の値、範囲外の値は採用しません。同一地点での通信失敗時には直前の有効値を維持します。初回取得前は手動設定を使います。実行PCの時計を合わせてください。

## データ出典と通信先

本プロジェクトは以下の情報を加工して表示します。Open-Meteo へは原点の緯度・経度を小数点以下4桁で送信します。気象庁からは全国分のデータを取得し、端末内で観測所を選びます。

- 気象庁 [アメダス](https://www.jma.go.jp/bosai/amedas/)・[観測項目の解説](https://www.jma.go.jp/jma/kishou/know/amedas/kaisetsu.html)・[観測所一覧](https://www.jma.go.jp/bosai/amedas/const/amedastable.json)・[最新時刻](https://www.jma.go.jp/bosai/amedas/data/latest_time.txt)。防災情報サイトの表示用 JSON は形式や配信先が変わる場合があります。
- 気象庁ほかの気象モデルを [Open-Meteo Weather Forecast API](https://open-meteo.com/en/docs) 経由で取得。
- [ECMWF](https://www.ecmwf.int/) の波浪モデルを [Open-Meteo Marine Weather API](https://open-meteo.com/en/docs/marine-weather-api) 経由で取得。

既定の接続先は [Open-Meteo の非商用無料API](https://open-meteo.com/en/terms) です。公開・配布時には [出典表示とライセンス](https://open-meteo.com/en/licence) を確認してください。
