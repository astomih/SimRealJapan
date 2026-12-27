# 日本の乗り物

[Blenderでの一覧レンダー](../../Art/Vehicles/Preview/Fleet.png) は比較しやすいように表示倍率を個別に変えています。UE5.5 のコンテンツブラウザで `/Game/Vehicles` を開き、スタティックメッシュをレベルにドラッグしてください。スケール1で実寸、前方は +X、上方は +Z です。

| メッシュ | モデル | 全長（突起を含む概算） | Z=0 の位置 | Blender |
|---|---|---:|---|---|
| SM_Kei | 丸目の軽ハイトワゴン | 3.46 m | タイヤ接地面 | [Kei.blend](../../Art/Vehicles/Kei.blend) |
| SM_Train | 緑帯の通勤電車・両運転台1両 | 20.73 m | 車輪の接地面 | [Train.blend](../../Art/Vehicles/Train.blend) |
| SM_Ferry | 離島航路のフェリー「あさなぎ」 | 52.19 m | 喫水線。船底は約2.8 m下 | [Ferry.blend](../../Art/Vehicles/Ferry.blend) |
| SM_Jet | ひので航空の双発旅客機・脚下げ状態 | 37.51 m | タイヤ接地面 | [Jet.blend](../../Art/Vehicles/Jet.blend) |

外観用のオリジナルモデルです。車体・窓・標識等の色は `Materials/MI_*` の Paint、Metallic、Roughness から調整できます。同色のマテリアルは共用しているため、1台だけ変更する場合はインスタンスを複製して対象スロットに割り当てます。窓は不透明で、内部や運転システム、リグ、専用の衝突形状は含みません。

## モデルを編集する

Blender 4.5 LTS の各ファイルで、車輪や台車、上部構造、エンジンなどの部品を個別に編集できます。機体の文字と行先表示はメッシュです。FBX 再出力時は `assembly` コレクション内のメッシュのみを選択し、撮影用の床・照明・カメラは除外してください。書き出し済みの [FBX](../../Art/Vehicles/FBX) もあります。

## 元の形状をスクリプトから再生成する

[build.py](../../Art/Vehicles/build.py) は同名の blend・FBX・画像を上書きします。手作業の変更がある場合は別名で保存してください。形状と塗装は同じフォルダの車種別 Python ファイルで定義し、文字生成には Windows の BIZ UDゴシック Bold と Arial Bold を使っています。

プロジェクト直下から PowerShell で、例として軽ワゴンだけを生成するコマンドです。車種名を省くと全4種類を生成します。

```powershell
& 'C:/Program Files/Blender Foundation/Blender 4.5/blender.exe' -b --factory-startup --python-exit-code 1 -P ./Art/Vehicles/build.py -- Kei
```

[lineup.py](../../Art/Vehicles/lineup.py) は4つの blend から一覧を描画します。[import_ue.py](../../Art/Vehicles/import_ue.py) は UE5.5 の PythonScriptPlugin 用の初回インポート処理で、既存アセットをスキップします。変更した FBX を反映する場合は UE 側で対象メッシュの「再インポート」を使用してください。
