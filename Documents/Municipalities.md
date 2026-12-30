# 都道府県・市区町村から移動する

`TokyoStation` の Play 開始時は、既定で東京都の千代田区役所付近を上空から見下ろします。起動直後から PLATEAU の地形・建物と国土地理院の航空写真を読み込みます。

プレイ中に **M** または Xbox コントローラーの **View**（左側の小さいボタン）で地域を開きます。最初に都道府県、次に市区町村を選び、決定するとその役所付近を自由視点で見下ろします。

[選択画面](../Art/Locations/Menu.png) ・ [大阪市北区の建物と航空写真](../Art/Locations/Osaka.png) ・ [軽井沢町の地形と航空写真](../Art/Locations/Karuizawa.png)

| 操作 | コントローラー | キーボード |
|---|---|---|
| 開く・閉じる | View | M |
| 項目を移動 | 十字キー上下・左スティック上下 | ↑ ↓ |
| 都道府県・市区町村の列を移動 | 十字キー左右 | ← → |
| 9件ずつ移動 | LB / RB | Page Up / Page Down |
| PLATEAU の建物がある候補に絞る | Y | F |
| 市区町村の列へ進む・移動を確定 | A | Enter |
| 変更せず閉じる | B | Backspace |
| 地域の選択画面から千代田区役所付近に戻る | X | Home |

地域移動は実行中のワールドに適用します。地名と緯度経度はオフラインで引けますが、地形・航空写真・建物のストリーミングにはネット接続が必要です。建物は収録範囲や時期によって一部だけ表示される場合があります。画面の LOD はリクエストする建物データの区分です。

起動時と地域移動時は自由視点になり、東京専用の陸地・海底・海面を隠します。 **Y / Tab** から乗り物を選んで **A / Enter** を押すと、[開始地点と進行方向を指定](Vehicles.md#開始地点を選ぶ)できます。フェリーの操縦中は船の周囲に CustomWater の水面を表示します。マップファイルの保存内容は変わりません。

## 起動時の設定と直接指定

プロジェクトの [DefaultGame.ini](../Config/DefaultGame.ini) で両方を空欄にすると千代田区（自治体コード `13101`）から始まります。次の例は大阪市北区から起動します。

```ini
[/Script/SimRealJapan.JapanNavigator]
StartupPrefecture=大阪府
StartupMunicipality=大阪市北区
```

- 起動引数の `-Municipality=27127` は設定ファイルより優先されます。自治体コードは先頭のゼロを含めて5桁です。
- ゲーム内コンソールでは `GoToCity 神奈川県 横浜市中区` で移動し、`TokyoStation` で千代田区に戻ります。以前の平坦な試走路と東京湾の海面を使う場合は `TokyoTestCourse` を実行します。区を指定するときは市名から続けて入力してください。
- Blueprint では `Find Municipality` が緯度・経度・自治体コードなどを返します。`RideController` の `Navigator` に対する `Go To Municipality` で移動できます。該当なし、または同一都道府県内に同名の区が複数ある場合、移動せず false を返します。

## 振り向いたときのタイル読み込み

建物と地形のタイルは Cesium for Unreal が選択して読み込み、UE が描画します。カメラを振ると新たに視野に入ったタイルの処理が集中するため、建物の同時読み込み数と視野外の先読みを抑え、直前まで見ていた範囲の再利用を優先します。初めて見る方向の建物は、旋回中や直後に少し遅れて詳細が表示される場合があります。

通常は自動設定です。変更する場合は、上記の `[/Script/SimRealJapan.JapanNavigator]` セクションに必要な行を追加して再起動します。

| 設定と既定値 | 効果 |
|---|---|
| `BuildingCacheMiB=0` | 建物タイルの保持量をメインメモリと専用VRAMに応じて256〜6144 MiBで自動選択。正の値でMiB単位の指定が可能です。 |
| `BuildingLoads=10` | 建物タイルの同時読み込み数。処理が集中する場合は小さく、表示までの待ち時間が長い場合は大きくします。 |
| `bPreloadBuildingSiblings=False` | 同じ親を持つ視野外の建物タイルの先読みを抑えます。 |
| `TileBudgetMs=1.5` | 建物・地形の各タイルセットで、ゲームスレッドの読み込みと解放にそれぞれ割り当てる時間の目安です。 |

キャッシュは事前に確保する容量ではありません。表示に必要なタイルは目標量を超えて保持されることがあり、実際のVRAM消費量とも異なります。旧設定と比較するには上から順に `256`、`20`、`True`、`5.0` を指定します。

### 旋回テスト

`TokyoStation` をゲームとして起動し、千代田区の初期自由視点でコンソールから `Automation RunTests SimRealJapan.Performance.CameraTurn` を実行します。計測中は入力せず、時刻・天候・解像度・カメラ位置を揃えてください。固定フレームレートは解除します。

2秒静止した後、1秒かけて180度旋回し、1秒待機する動作を4回繰り返します。ログの `TurnBench` で静止、初回旋回、残り3回の旋回を比較できます。各旋回は停止直後の0.3秒も含みます。`p95` は95%のフレームがその時間内に完了したことを示す値で、単位はミリ秒です。

千代田区役所付近の初期視点での計測例です。Windows、UE 5.5 の `-game`、Core i7-14700F、RTX 4070 Ti SUPER、RAM 32 GB、1920×1080、VSync オフ、固定した雨天で比較しました。旧設定は1回、自動設定は2回計測し、後者は実測の範囲を記載しています。

| カメラ操作 | 旧設定の平均 fps | 自動設定の平均 fps | 旧設定の p95 | 自動設定の p95 |
|---|---:|---:|---:|---:|
| 静止 | 138 | 135〜137 | 8.1 ms | 8.1〜8.3 ms |
| 初回の旋回 | 57 | 83〜112 | 29.8 ms | 12.2〜15.8 ms |
| 2〜4回目の旋回 | 39 | 79 | 49.9 ms | 20.8〜21.1 ms |

タイルの取得状況やキャッシュ状態で結果は変動します。自動設定でも初回の旋回で最長約92 msのフレームを観測しました。実行中の画質設定や解像度を下げる処理はありません。

## Cesium ion を使う

既定では建物と地形を PLATEAU、航空写真を国土地理院から直接取得します。Cesium ion を使う場合も、地名と緯度経度はローカルの CSV から検索します。

1. [Cesium ion のトークン管理画面](https://ion.cesium.com/tokens) で、使用するアセットに限定した `assets:read` トークンを用意します。[アクセス権限の解説](https://cesium.com/learn/ion/cesium-ion-access-tokens/)も参照してください。
2. プロジェクト直下の `Saved/CesiumIonToken.txt` に、トークン本体だけを UTF-8 で1行書きます。ファイルがなければ作成します。引用符や `Bearer` は付けません。前後の空白と末尾の改行は取り除かれます。
3. [DefaultGame.ini](../Config/DefaultGame.ini) の既存の `[/Script/SimRealJapan.JapanNavigator]` で `bUseCesiumIon=True` に変更し、エディタを再起動します。設定ファイルを変えずに1回だけ試す場合は起動引数に `-UseCesiumIon` を追加します。

```ini
[/Script/SimRealJapan.JapanNavigator]
bUseCesiumIon=True
IonTokenFile=Saved/CesiumIonToken.txt
IonBuildingsAssetID=96188
IonTerrainAssetID=1
IonImageryAssetID=0
```

| 設定 | この例で使うデータ | 0 を指定した場合 |
|---|---|---|
| `IonBuildingsAssetID` | [Cesium OSM Buildings](https://ion.cesium.com/assetdepot/96188) | PLATEAU の建物 |
| `IonTerrainAssetID` | [Cesium World Terrain](https://ion.cesium.com/assetdepot/1) | PLATEAU の地形 |
| `IonImageryAssetID` | 地理院タイル。ion の画像を使う場合は IMAGERY の ID に変更 | 地理院タイル |

起動時の千代田区にも建物・地形・航空写真の設定が適用されます。PLATEAU の建物を残して地形だけを ion にする場合は、上の例で `IonBuildingsAssetID=0` にします。

建物に ion を指定すると、全市区町村で同じ 3D Tiles アセットを使います。表示範囲はそのアセットの収録範囲に依存します。PLATEAU の LOD 表示と建物の絞り込みは無効になります。

### トークンの保管と接続エラー

- `IonTokenFile` はプロジェクト直下からの相対パスまたは絶対パスです。トークンは Play 開始時に読み込みます。既定のファイルは Git の管理対象外です。配布時には同梱せず、実行先で別途用意してください。
- トークンを INI やコマンドラインに直接記載しないでください。実行中だけ使う設定に読み込み、プロジェクト共通の Cesium ion サーバーアセットには保存しません。
- ファイルがない、空、または複数行の場合は直接取得に戻ります。ion のアセット初期読み込みに失敗した場合は、そのレイヤーだけを同じプレイ中は直接取得に戻します。範囲外で建物が表示されない場合や、個別タイルの欠損では切り替わりません。
- Output Log を `LogMunicipality` で絞ると、有効なアセット ID と切り替え状況を確認できます。トークンを更新したら Play を再開してください。

## 連動と出典

[JapanNavigator](../Source/SimRealJapan/JapanNavigator.cpp) は CesiumGeoreference の原点を経度・緯度・楕円体高の順に設定します。仮の高さ 36 m から開始し、地形の高さを取得できた時点で補正します。移動後は [天気と波浪](LiveWeather.md) も新しい座標を参照します。連続移動時は気象 API の問い合わせ間隔が適用されます。

- [Japan.csv](../Content/Locations/Japan.csv) は [Code for FUKUI の localgovjp](https://github.com/code4fukui/localgovjp)（CC0）の代表座標と、国土交通省 [PLATEAU 配信サービスのデータカタログ](https://api.plateauview.mlit.go.jp/datacatalog/plateau-datasets) の建築物の収録情報を加工したものです。行政界の中心や現庁舎の正確な位置を保証するものではありません。[浜松市の区再編](https://www.city.hamamatsu.shizuoka.jp/ksh/imf/tkdk.html) を反映し、中央区・浜名区・天竜区には旧中区・浜北区・天竜区の位置を使っています。
- 建物は国土交通省 [PLATEAU 3D Tiles](https://docs.plateauview.mlit.go.jp/datasets/3d-tiles/) の自治体コード別の複合 tileset を使います。カタログに LOD2 があれば優先し、なければ LOD1 を選びます。政令指定都市の市全体には区をまとめた LOD1 を使い、浜松市の新区に個別データがない場合は市全体を参照します。URL の `latest` はその種類の最新年度を参照します。元の千代田区のレイヤーか `MunicipalityBuildings` タグの付いた URL レイヤーだけを切り替えます。
- 地形は [PLATEAU Terrain](https://docs.plateauview.mlit.go.jp/datasets/terrain/)（国土交通省・国土地理院）、画像は [地理院タイル「写真」](https://maps.gsi.go.jp/development/ichiran.html#seamlessphoto)（国土地理院）を使用しています。
- 配信対象の追加や変更を取り込む場合は、プロジェクト直下で `py -3 Tools/Locations/build_catalog.py` を実行して [カタログ生成処理](../Tools/Locations/build_catalog.py) から CSV を更新し、エディタを再起動します。
