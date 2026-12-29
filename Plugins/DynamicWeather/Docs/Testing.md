# 検証記録と再実行

## 検証環境

Windows、UE 5.5.4（CL 40574608）、VS 2022、MSVC 14.52、Windows SDK 10.0.22621.0。RTX 4070 Ti SUPER、D3D12、PCD3D_SM5、1280×720。検証用 C++ プロジェクト DWLab にプラグインを明示的に読み込み、既存プロジェクトの設定とマップを変更せずに検証した。

| 項目 | 結果 |
| --- | --- |
| SimRealJapanEditor Win64 Development | `-EnablePlugin=DynamicWeather` でビルド成功。ホストの既存マップでの統合動作は未確認 |
| DWLabEditor / DWLab Win64 Development | ビルド、Cook、Stage、Pak、実行に成功。既定マップとして WeatherLab をロード |
| DynamicWeather.EmptyPIE | 空のレベルに Actor を 1 体生成し、PIE の World 登録、雲の有効化、時刻変更時の太陽回転を確認 |
| DynamicWeather.Model | 補間、変化順、濡れ、排水・蒸発、積雪・融雪・着氷、赤道春分の太陽、倍率と巻き戻し、移流の連続性、雷のシードを確認 |
| DynamicWeather.World | 中断・再遷移、風の高度差、雲内外の密度、降水、屋根、局所霧と上昇流、遮蔽領域の削除、別 World の登録分離、JSON と手続き生成、Niagara アセットを確認 |
| DynamicWeather.Preview | Standalone とパッケージ版で 15 条件を撮影。豪雨で着弾用レンダーターゲットの生成も確認 |
| DWGenerate | テクスチャ、材質、音源、Niagara、プリセット、マップを生成。再実行前後で 41 ファイルの SHA-256 が一致 |

UBT の非推奨ツールチェーン警告および ShaderCompileWorker の Windows ジョブオブジェクトに関する警告が出た。BuildCookRun の終了コードは 0。初回の描画時は雲のシェーダー準備が遅れることがある。撮影テストはコンパイル中に最大 180 秒待つ。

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

画像は実行先の Saved/DW*.png。Day、Inside（3450 m）、Above（4500 m）、Dusk、Rain、Snow、Night、Clear、Rays、Shower、Covered、RainShaft、Fog、Flight（2050 m、250 m/s）、Storm を使う。明るさと形状を画像比較で自動判定する機能はない。

| 雲の切れ間 | 雲の上 | 雷雨 |
| --- | --- | --- |
| ![逆光](Images/DWRays.png) | ![上空](Images/DWAbove.png) | ![雷](Images/DWStorm.png) |

雲上からは遠景の境界と雲の側面に縞が見え、高速移動時は輪郭に粒状感が残る。雲の隙間に光が見えるが、地上まで伸びる明瞭な光芒と局所的な雨脚の見え方は追加調整が必要。降水の停止は屋根の下で確認した。屋根下だけ乾いた状態にするには地表側で Exposure を設定する。月と虹の画角、音源の聴感、反射・波紋の数値精度、長距離飛行のゴーストは未検証。

## 計測

Win64 Development のパッケージ版で High を選択したときの各シーン撮影直前の 1 サンプル。ゲーム全体の値で、プラグイン単体の差分、時間平均、総 VRAM 使用量ではない。

| シーン | Game Thread (ms) | GPU (ms) | RHI テクスチャ (MiB) |
| --- | ---: | ---: | ---: |
| Day | 0.55 | 2.52 | 284.1 |
| Inside | 0.48 | 2.20 | 284.1 |
| Above | 0.50 | 2.33 | 284.1 |
| Shower | 0.57 | 2.37 | 284.6 |
| Flight | 0.49 | 2.43 | 284.6 |
| Storm | 0.54 | 2.47 | 284.6 |

ログの DW profile と `stat unit`、`stat gpu`、`stat RHI` で確認する。比較には同一端末・解像度・カメラ経路で再計測する。Linux、他の UE バージョン、Shipping、実サービス HTTP 通信、専用 GPU 別の目標 FPS は未検証。
