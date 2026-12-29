# 検証記録と再実行

## 0.2 検証環境

Windows、UE 5.5.4（CL 40574608）、VS 2022、MSVC 14.52、Windows SDK 10.0.22621.0。RTX 4070 Ti SUPER、D3D12、PCD3D_SM5、1280×720。検証用 C++ プロジェクト DWLab にプラグインを明示的に読み込み、既存プロジェクトの設定とマップを変更せずに検証した。

| 項目 | 結果 |
| --- | --- |
| SimRealJapanEditor Win64 Development | `-EnablePlugin=DynamicWeather` でビルド成功。ホストの既存マップでの統合動作は未確認 |
| DWLabEditor / DWLab Win64 Development | ビルド、Cook、Stage、Pak、実行に成功。既定マップとして WeatherLab をロード |
| DynamicWeather.EmptyPIE | 空のレベルに Actor を 1 体生成し、PIE の World 登録、雲の有効化、時刻変更時の太陽回転を確認 |
| DynamicWeather.Model | 補間、変化順、濡れ、排水・蒸発、積雪・融雪・着氷、赤道春分の太陽、倍率と巻き戻し、移流の連続性、雷のシードを確認 |
| DynamicWeather.World | 中断・再遷移、風の高度差、雲内外の密度、降水、屋根、局所霧と上昇流、遮蔽領域の削除、別 World の登録分離、JSON と手続き生成、Niagara、雲種の連続混合、上下の層と中間の空白、橋とトンネルの出入口、既存ライトと霧の参照解除、Low のミップと High の影距離を確認 |
| DynamicWeather.Preview | Standalone とパッケージ版で 19 条件を撮影。豪雨の波紋ターゲット、正射影の深度、静止時のキャプチャ回数、雷の分岐数と鉛直方向の広がりを確認 |
| DWGenerate | テクスチャ、材質、音源、Niagara、プリセット、マップを生成。再実行前後で 43 ファイルの SHA-256 が一致 |

UBT の非推奨ツールチェーン警告および ShaderCompileWorker の Windows ジョブオブジェクトに関する警告が出た。BuildCookRun の終了コードは 0。初回の描画時は雲のシェーダー準備が遅れることがある。今回のフルコンパイルでも一部の雲のシェーダーが 30 秒を超えた。撮影テストはコンパイル中に最大 180 秒待つ。

外部ディレクトリから読み込む場合、プラグイン直下に以前の Binaries が残っているとテストプロジェクトで作成した DLL より先に読み込むことがある。今回は初期の結果を破棄し、以前の成果物を分離して再実行した。確認には PowerShell で `(Get-Process -Id $editorPid).Modules | Where-Object ModuleName -Like '*DynamicWeather*' | Select-Object FileName` を使う。描画テストのログに `DW roof verification` と `DW ribbon` が出ることも確認する。

## ビルド・生成

Windows の PowerShell 例。空の検証用プロジェクトでプロジェクト名とパスを読み替える。通常は生成済み Content を使用できる。

```powershell
$engine = 'C:\Program Files\Epic Games\UE_5.5\Engine'
$project = 'D:\DWLab\DWLab.uproject'
$editor = "$engine\Binaries\Win64\UnrealEditor.exe"
$commandlet = "$engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& "$engine\Build\BatchFiles\Build.bat" DWLabEditor Win64 Development "-Project=$project" -WaitMutex
& $commandlet $project -run=DWGenerate -Seed=42 -nullrhi -nosound -unattended
```

生成はパッケージ名ごとに未作成のものだけを対象にする。シード変更時は別の作業コピーで Content のない状態から一式を生成し、DA_Field、対応する 5 枚のテクスチャ、M_DWCloud の組み合わせを揃える。変更済みアセットを残したプロジェクトに対して強制上書きを行うオプションはない。

## 自動テスト

EmptyPIE は新規レベルを開く。未保存の編集がない検証用プロジェクトで実行する。ゲーム用 3 テストは WeatherLab を指定する。DWShots を省略すると画像保存、飛行の待機と計測は省略される。

```powershell
& $editor $project -unattended '-ExecCmds=Automation RunTests DynamicWeather.EmptyPIE' '-TestExit=Automation Test Queue Empty'
& $editor $project /DynamicWeather/Maps/WeatherLab -game -windowed -ResX=1280 -ResY=720 -unattended -DWShots '-ExecCmds=Automation RunTests DynamicWeather' '-TestExit=Automation Test Queue Empty'
& "$engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -platform=Win64 -clientconfig=Development -map=/DynamicWeather/Maps/WeatherLab -build -cook -stage -pak -package -unattended -nop4
```

テスト用プロジェクトの Packaging では `/DynamicWeather` を常時 Cook 対象とし、Maps to Cook に WeatherLab を指定した。パッケージ版はゲームの実行ファイルに `-DWShots` と上記の ExecCmds、TestExit、解像度を渡す。

## 目視確認

画像は実行先の Saved/DW*.png。Day、Inside（3450 m）、Above（4500 m）、Between（5100 m）、Dusk、Rain、Snow、Night、Clear、Rays、Shower、Covered、Tunnel、Bridge、RainShaft、Fog、Flight（2050 m、250 m/s）、Bolt、Storm を使う。明るさと形状を画像比較で自動判定する機能はない。

| 雲の切れ間 | 雲の上 | 雷雨 |
| --- | --- | --- |
| ![逆光](Images/DWRays.png) | ![上空](Images/DWAbove.png) | ![雷](Images/DWStorm.png) |

| 下層雲と上層雲の間 | 高架下と遮蔽マップ | 分岐する稲妻 |
| --- | --- | --- |
| ![二層の雲](Images/DWBetween.png) | ![高架](Images/DWBridge.png) | ![放電](Images/DWBolt.png) |

[Weather Map](Images/DWClear.png) と [トンネル内](Images/DWTunnel.png) も比較に使える。WeatherLab は 40 km 角の地面を 9 × 9 に配置する。地面を一辺 380 km の単一メッシュにした試行では深度に −100 cm の誤差が出た。遮蔽用の MID は中央と構造物のみで生成する。

High の Covered ではテスト時に 1 回だけ 256² の深度を読み戻す。屋根上面 522.5 cm、路面 0 cm、非対称位置の屋根上面 522.5 cm を許容誤差 4 cm で照合する。Standalone とパッケージ版の最終測定はいずれも 522.5、0.0、522.5 cm。地表など 51 コンポーネントに深度テクスチャが接続され、視点切り替えを含む約 2.5 秒のキャプチャは 3 回だった。通常の描画では読み戻さない。Bridge では視点を覆う橙の長方形と、実際に反射が消える範囲を比較する。Clear では Weather Map の RGB と視点の十字を表示する。雷は Bolt と Storm で 4 本の Ribbon を確認した。

雲上からは遠景の境界と雲の側面に縞が見え、高速移動時は輪郭に粒状感が残る。雲の隙間に光が見えるが、地上まで伸びる明瞭な光芒と局所的な雨脚の見え方は追加調整が必要。[屋根の内外](Images/DWCovered.png) で地表の反射と降水の差を確認した。月と虹の画角、音源の聴感、反射・波紋の数値精度、長距離飛行のゴーストは未検証。

## 計測

Win64 Development のパッケージ版で High を選択したときの各シーン撮影直前の 1 サンプル。Standalone の撮影も同時に動かしたため、競合を含む動作確認値。並行実行中の Standalone 側では GPU が 80 ms を超えるフレームもあった。ゲーム全体の値で、プラグイン単体の差分、時間平均、総 VRAM 使用量ではない。

| シーン | Game Thread (ms) | GPU (ms) | RHI テクスチャ (MiB) |
| --- | ---: | ---: | ---: |
| Day | 0.58 | 2.67 | 284.1 |
| Inside | 0.51 | 2.33 | 284.1 |
| Above | 0.73 | 2.60 | 284.1 |
| Between | 0.55 | 2.39 | 284.1 |
| Shower | 0.60 | 2.42 | 285.0 |
| Covered | 0.65 | 2.41 | 285.0 |
| Bridge | 0.57 | 2.45 | 285.0 |
| Flight | 0.52 | 2.69 | 285.0 |
| Storm | 0.84 | 2.58 | 285.0 |

ログの DW profile と `stat unit`、`stat gpu`、`stat RHI` で確認する。比較には同一端末・解像度・カメラ経路で再計測する。Linux は今回の検証対象外。他の UE バージョン、Shipping、実サービス HTTP 通信、専用 GPU 別の目標 FPS は未検証。
