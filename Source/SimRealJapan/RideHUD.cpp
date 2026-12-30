#include "RideGameMode.h"
#include "JapanNavigator.h"
#include "WeatherMenu.h"
#include "LiveWeatherSubsystem.h"
#include "DynamicWeatherSubsystem.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"

void ARideHUD::BeginPlay()
{
    Super::BeginPlay();
    for (const TCHAR* Name : {TEXT("Kei"),TEXT("Train"),TEXT("Ferry"),TEXT("Jet")})
    {
        const FString Path = FString::Printf(TEXT("/Game/Vehicles/Selector/T_%s.T_%s"),Name,Name);
        Pictures.Add(LoadObject<UTexture2D>(nullptr,*Path));
    }
}

void ARideHUD::DrawHUD()
{
    Super::DrawHUD();
    const auto* PC = Cast<ARideController>(PlayerOwner);
    if (!PC || !Canvas || !GEngine) return;
    const float W = Canvas->SizeX, H = Canvas->SizeY;
    const float S = FMath::Min(W / 1280.f,H / 720.f);
    const float X = (W - S * 1280.f) / 2;
    const float Y = (H - S * 720.f) / 2;
    // sRGB swatches shared by the menus, map and driving instruments.
    const FLinearColor White(FColor(248,248,248)), Muted(FColor(185,185,185));
    const FLinearColor Ink(FColor(8,8,8)), Panel(FColor(23,23,23)), Raised(FColor(44,44,44));
    const FLinearColor Rule(FColor(66,66,66)), Accent(FColor(255,193,66)), Warning(FColor(255,113,69));
    const FLinearColor Glass(0,0,0,.93f), Shade(0,0,0,.73f);
    const TCHAR* Names[] = {TEXT("軽ワゴン"),TEXT("通勤電車"),TEXT("フェリー"),TEXT("旅客機")};
    const TCHAR* Routes[] = {TEXT("周回道路"),TEXT("環状線"),TEXT("東京湾"),TEXT("東京湾上空")};
    const TCHAR* Hints[] = {TEXT("左スティック  操舵     A  停車中に前進 / 後退"),
        TEXT("線路に沿って走行     A  停車中に前進 / 後退"),
        TEXT("左スティック  操舵     A  停船中に前進 / 後退"),
        TEXT("左スティック  ロール / ピッチ     LB・RB  ヨー")};
    auto Box = [&](float L,float T,float Width,float Height,FLinearColor Color)
    {
        DrawRect(Color,X+L*S,Y+T*S,Width*S,Height*S);
    };
    UFont* Font = GEngine->GetLargeFont();
    float TW, TH;
    GetTextSize(TEXT("Mg"),TW,TH,Font,1.f);
    auto Text = [&](float L,float T,const FString& String,float Size,FLinearColor Color,bool Center=false)
    {
        FSlateFontInfo Info = Font->GetLegacySlateFontInfo();
        Info.Size = FMath::Max(8,FMath::RoundToInt(Info.Size*Size*S/FMath::Max(1.f,TH)));
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(X+L*S),FMath::RoundToInt(Y+T*S)),
            FText::FromString(String),Info,Color);
        Item.bCentreX = Center;
        Canvas->DrawItem(Item);
    };
    auto Hint = [&](float L,float T,float Width,const TCHAR* Keys,const TCHAR* Label,bool Primary=false)
    {
        Box(L,T,Width,29,Primary ? Accent : Rule);
        if (!Primary) Box(L+1,T+1,Width-2,27,Raised);
        Text(L+Width*.5f,T+5,Keys,16,Primary ? Ink : White,true);
        Text(L+Width+11,T+4,Label,18,Primary ? White : Muted);
    };
    auto Window = [&](float L,float T,float Width,float Height,const TCHAR* Title)
    {
        DrawRect(Shade,0,0,W,H);
        Box(L-1,T-1,Width+2,Height+2,Rule);
        Box(L,T,Width,Height,Ink);
        Box(L+32,T+28,4,30,Accent);
        Text(L+50,T+22,Title,33,White);
    };
    if (PC->WeatherOpen())
    {
        auto* Live=GetWorld()->GetSubsystem<ULiveWeatherSubsystem>();
        if (!Live) return;
        const auto& Settings=Live->Settings;
        const int Page=PC->WeatherPage;
        const int Row=PC->WeatherRow;
        const bool LiveMode=Settings.bLiveWeather;
        const auto* Weather=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()->GetWeatherActor();
        const FWeatherState State=Weather ? Weather->GetWeatherState() : Settings.Manual;
        Box(28,28,564,664,Glass);
        Box(28,28,4,664,Accent);
        Text(56,47,TEXT("環境設定"),30,White);
        Text(236,58,TEXT("WEATHER    /    JAPAN"),14,Muted);
        Text(514,54,LiveMode ? TEXT("LIVE") : TEXT("手動"),19,Accent,true);
        for (int I=0;I<UE_ARRAY_COUNT(WeatherMenu::Tabs);++I)
        {
            Box(56+I*127,98,124,38,Page==I ? Accent : Raised);
            Text(118+I*127,106,WeatherMenu::Tabs[I],18,Page==I ? Ink : White,true);
        }
        WeatherMenu::Show(*Live,Page,[&](int I,const TCHAR* Label,const FString& Value)
        {
            const float Top=149+I*38;
            const bool Focus=I==Row;
            Box(56,Top,505,36,Focus ? White : Panel);
            if (Focus) Box(56,Top,5,36,Accent);
            Text(72,Top+7,Label,18,Focus ? Ink : White);
            Text(446,Top+7,Value,18,Focus ? Ink : Muted,true);
            if (Focus && (Page || I<5))
            {
                Text(346,Top+6,TEXT("<"),19,Ink);
                Text(539,Top+6,TEXT(">"),19,Ink);
            }
        });
        const TCHAR* Help=Page==0 ? TEXT("取得先  ・  アメダス / Open-Meteo") :
            Page==1 ? TEXT("変更すると天候は手動になります") :
            Page==2 ? TEXT("時刻・波の編集で該当する同期を解除") :
            TEXT("雲の密度・高度・厚さ・侵食は手動設定");
        Text(57,500,Help,16,Muted);
        Text(57,528,Live->FileStatus+(Live->bDirty ? TEXT("    * 未保存") : TEXT("")),17,Accent);
        Box(57,563,503,1,Rule);
        Text(57,579,TEXT("↑↓  選択    ←→  変更    A / Enter  実行"),17,White);
        Text(57,611,TEXT("LB・RB / PgUp・PgDn  ページ    B / Backspace  閉じる"),16,Muted);
        Text(57,646,TEXT("X / F5   保存           Y / F9   読込"),18,White);
        Box(837,28,415,233,Glass);
        Box(837,28,415,3,Accent);
        Text(859,46,Weather ? TEXT("DynamicWeather") : TEXT("従来の天候表示"),20,White);
        if (Weather)
        {
            const auto* Clock=Weather->Time.Get();
            const FDateTime Local=Clock->Clock.DateTimeUTC+FTimespan::FromHours(Clock->Location.TimeZoneOffsetHours);
            Text(1100,48,Local.ToString(TEXT("%m/%d  %H:%M")),17,Accent);
            Text(859,78,FString::Printf(TEXT("%.4f° N    %.4f° E"),Clock->Location.Latitude,Clock->Location.Longitude),16,Muted);
        }
        Text(859,104,Live->SyncStatus(),17,Accent);
        Text(859,132,FString::Printf(TEXT("%.1f °C    風 %.1f m/s    雲量 %.0f %%"),State.TemperatureC,State.WindVelocityMPS.Size2D(),State.CloudCoverage*100),18,White);
        Text(859,158,FString::Printf(TEXT("雨 %.1f mm/h    雪 %.1f mm/h"),State.RainRateMMPerHour,State.SnowRateMMPerHour),17,White);
        Box(859,187,369,1,Rule);
        Text(859,195,Live->WaveStatus(),16,Muted);
        const auto& Waves=Live->Waves;
        Text(859,220,FString::Printf(TEXT("Hs %.2f m    Tp %.1f s    波向 %.0f°"),
            Waves.bValid ? Waves.HsMeters : Settings.WaveHeightM,Waves.bValid ? Waves.TpSeconds : Settings.PeakPeriodS,
            Waves.bValid ? Waves.FromDegrees : Settings.WaveFromDegrees),17,White);
        return;
    }
    const UJapanNavigator& Nav = *PC->Navigator;
    if (Nav.bOpen)
    {
        Window(96,62,1088,596,TEXT("地域を選択"));
        const bool IonBuildings = Nav.UsesIonBuildings();
        if (IonBuildings) Text(939,96,TEXT("Cesium ion  3D Tiles"),18,Accent);
        else Hint(880,91,64,TEXT("Y / F"),Nav.bFilter ? TEXT("建物モデルありのみ") : TEXT("すべての市区町村"),Nav.bFilter);
        auto List = [&](bool Cities,float L,float Width)
        {
            const int32 Num = Cities ? Nav.CityRows.Num() : Nav.Prefectures.Num();
            const int32 Index = Cities ? Nav.CityIndex : Nav.PrefIndex;
            const bool Active = Nav.bCities == Cities;
            Box(L,148,Width,393,Panel);
            Text(L+16,161,Cities ? TEXT("市区町村") : TEXT("都道府県"),19,Active ? Accent : White);
            Text(L+Width-56,162,FString::Printf(TEXT("%d / %d"),Num ? Index+1 : 0,Num),16,Muted,true);
            Box(L+16,190,Width-32,1,Rule);
            if (!Num) Text(L+16,216,TEXT("該当なし  ・  Y / F で全件表示"),17,Muted);
            const int32 Start = FMath::Clamp(Index-4,0,FMath::Max(0,Num-9));
            for (int32 I=Start; I<FMath::Min(Num,Start+9); ++I)
            {
                const float Top = 198 + (I-Start)*37;
                const bool Focus = I == Index && Active;
                if (I==Index)
                {
                    Box(L+6,Top,Width-12,35,Focus ? White : Raised);
                    if (Focus) Box(L+6,Top,5,35,Accent);
                }
                const FJapanPlace* Row = Cities ? &UJapanNavigator::Places()[Nav.CityRows[I]] : nullptr;
                Text(L+19,Top+7,Row ? Row->Municipality : Nav.Prefectures[I],19,Focus ? Ink : White);
                if (!IonBuildings && Row && Row->LOD)
                    Text(L+Width-70,Top+9,FString::Printf(TEXT("LOD%d"),Row->LOD),15,Focus ? Ink : Muted);
            }
        };
        List(false,128,230);
        List(true,370,350);
        Box(732,148,420,393,Panel);
        if (const FJapanPlace* Place = Nav.Highlighted())
        {
            Text(757,174,Place->Prefecture + TEXT("   /   ") + Place->Code,18,Muted);
            Text(757,208,Place->Municipality,31,White);
            Box(757,264,370,1,Rule);
            Text(757,291,TEXT("緯度"),18,Muted);
            Text(849,287,FString::Printf(TEXT("%.6f° N"),Place->Latitude),23,White);
            Text(757,336,TEXT("経度"),18,Muted);
            Text(849,332,FString::Printf(TEXT("%.6f° E"),Place->Longitude),23,White);
            Box(757,385,370,1,Rule);
            Box(758,420,8,8,(IonBuildings || Place->LOD) ? Accent : Muted);
            Text(779,412,IonBuildings ? FString(TEXT("Cesium ion  3D Tiles")) :
                Place->LOD ? FString::Printf(TEXT("PLATEAU 建築物  /  LOD%d"),Place->LOD)
                                    : FString(TEXT("建築物モデル未収録")),20,White);
            Text(757,454,TEXT("地形・航空写真を読み込みます"),17,Muted);
            Text(757,490,TEXT("役所付近の代表座標を使用"),17,Muted);
        }
        Text(129,555,TEXT("十字キー / ↑↓←→   選択        LB・RB / PgUp・PgDn   ページ送り"),17,Muted);
        if (!IonBuildings) Text(601,555,TEXT("Y / F   建物で絞り込み"),17,Muted);
        Box(128,590,1024,1,Rule);
        Hint(128,608,96,TEXT("A / Enter"),Nav.bCities ? TEXT("移動") : TEXT("市区町村へ"),true);
        Hint(397,608,145,TEXT("B / Backspace"),TEXT("閉じる"));
        if (!Nav.Error.IsEmpty()) Text(660,613,Nav.Error,15,Warning);
        else Hint(892,608,103,TEXT("X / Home"),TEXT("千代田区に戻る"));
        return;
    }
    if (PC->IsPlacing())
    {
        const auto& Pin = PC->Marker();
        const ERide Kind = static_cast<ERide>(PC->Highlight());
        const bool Valid = PC->PlacementError().IsEmpty();
        const FLinearColor Signal = Valid ? Accent : Warning;
        const FVector LLH = PC->MarkerLLH();
        const FString Region = Nav.bExploring ? Nav.Current.Prefecture+TEXT("  ")+Nav.Current.Municipality : FString(TEXT("東京駅・東京湾"));
        const FVector Forward = FRotator(0,Pin.Yaw,0).Vector();
        if (Kind==ERide::Train)
        {
            // Trace the actual generated loop on the north-up view.
            double Yaw;
            const FVector Origin = FRideDynamics::Course(70.,FRideDynamics::RailRadius,Yaw);
            const FRotator Rotate(0,Pin.Yaw-Yaw,0);
            FVector2D Prev = FVector2D::ZeroVector;
            bool Visible = false;
            for (int I=0; I<=144; ++I)
            {
                const double D = FRideDynamics::Length(FRideDynamics::RailRadius)*I/144.;
                const FVector Delta = FRideDynamics::Course(D,FRideDynamics::RailRadius,Yaw)-Origin;
                FVector2D XY = FVector2D::ZeroVector;
                const bool Current = PC->ProjectWorldLocationToScreen((Pin.Point+Rotate.RotateVector(Delta))*100.,XY);
                if (Current && Visible)
                {
                    DrawLine(Prev.X,Prev.Y,XY.X,XY.Y,Ink,5*S);
                    DrawLine(Prev.X,Prev.Y,XY.X,XY.Y,Signal,2*S);
                }
                Prev = XY;
                Visible = Current;
            }
        }
        auto Mark = [&](float A,float B,float C,float D)
        {
            const FVector2D Dir(Forward.X,Forward.Y), Right(-Forward.Y,Forward.X);
            const FVector2D U = FVector2D(W*.5,H*.5)+(Dir*A+Right*B)*S;
            const FVector2D V = FVector2D(W*.5,H*.5)+(Dir*C+Right*D)*S;
            DrawLine(U.X,U.Y,V.X,V.Y,Ink,7*S);
            DrawLine(U.X,U.Y,V.X,V.Y,Signal,3*S);
        };
        Mark(-19,0,-5,0); Mark(5,0,35,0); Mark(34,0,21,-9); Mark(34,0,21,9);
        Mark(0,-17,0,-5); Mark(0,5,0,17);
        Box(32,32,443,115,Glass);
        Box(32,32,4,115,Signal);
        Text(52,44,FString(TEXT("開始地点  /  "))+Names[PC->Highlight()],25,White);
        Text(52,82,Region,18,Muted);
        Text(52,111,FString::Printf(TEXT("%.6f° N     %.6f° E"),LLH.Y,LLH.X),19,White);
        Box(970,32,278,84,Glass);
        Text(990,46,TEXT("北 ↑     進行方向"),18,Muted);
        Text(1161,41,FString::Printf(TEXT("%03d°"),FMath::RoundToInt(FRotator::ClampAxis(Pin.Yaw+90.))%360),25,Signal);
        const bool bElevated = Kind==ERide::Train || Kind==ERide::Jet;
        Text(990,81,bElevated ? FString::Printf(TEXT("地上高   %.0f m"),Pin.Clearance) :
            FString::Printf(TEXT("視点の高さ   %.0f m"),PC->MapHeight()),17,White);
        Box(32,556,1216,132,Glass);
        const TCHAR* Prompt = Kind==ERide::Ferry ? TEXT("航空写真や地形を確認し、広い水面を選んでください") :
            Kind==ERide::Train ? TEXT("環状線を配置  ・  十字キー上下 / PgUp・PgDn  高さ") :
            Kind==ERide::Jet ? TEXT("上空から出発  ・  十字キー上下 / PgUp・PgDn  高さ") : TEXT("道路など開けた陸地を選んでください");
        Text(54,570,Valid ? FString(Prompt) : PC->PlacementError(),20,Valid ? White : Warning);
        Text(54,606,TEXT("左スティック / WASD   移動       右スティック左右 / Q・E   向き       RT・LT / ↑↓   拡大・縮小"),17,Muted);
        Hint(54,643,96,TEXT("A / Enter"),TEXT("ここから出発"),Valid);
        Hint(344,643,145,TEXT("B / Backspace"),TEXT("戻る"));
        if (Nav.bExploring) Text(878,649,Nav.MapCredits(),14,Muted);
        return;
    }
    if (PC->IsSelecting())
    {
        Window(76,134,1128,452,TEXT("乗り物を選択"));
        Text(995,169,TEXT("SIM REAL JAPAN"),18,Muted);
        for (int32 I=0; I<4; ++I)
        {
            const float L = 108 + I*270;
            const bool Selected = PC->Highlight() == I;
            Box(L,225,252,224,Selected ? Accent : Rule);
            Box(L+2,227,248,220,Selected ? Raised : Panel);
            if (Pictures.IsValidIndex(I) && Pictures[I])
                DrawTexture(Pictures[I],X+(L+2)*S,Y+227*S,248*S,160*S,0,0,1,1,
                    Selected ? FLinearColor::White : FLinearColor(.72f,.72f,.72f),BLEND_Opaque);
            Text(L+16,403,Names[I],22,Selected ? Accent : White);
            if (!Nav.bExploring) Text(L+150,407,Routes[I],16,Muted);
            if (Selected) Box(L,445,252,4,Accent);
        }
        Text(108,470,Nav.bExploring ? Nav.Current.Prefecture+TEXT("  ")+Nav.Current.Municipality+TEXT("  で開始地点を選びます") : FString(Hints[PC->Highlight()]),19,White);
        Box(108,513,1064,1,Rule);
        Hint(108,535,65,TEXT("←  →"),TEXT("選択"));
        Hint(297,535,95,TEXT("A / Enter"),Nav.bExploring ? TEXT("開始地点を選択") : TEXT("既定の地点"),true);
        if (!Nav.bExploring) Hint(602,535,68,TEXT("X / P"),TEXT("開始地点を選択"));
        Hint(944,535,145,TEXT("B / Backspace"),TEXT("戻る"));
        return;
    }
    if (!PC->IsDriving())
    {
        Box(32,32,257,149,Glass);
        Hint(49,137,88,TEXT("L3 / F6"),TEXT("環境設定"));
        Hint(49,47,88,TEXT("Y / Tab"),TEXT("乗り物を選択"));
        Hint(49,92,88,TEXT("View / M"),TEXT("地域を選択"));
        if (Nav.bExploring)
        {
            Box(32,577,557,111,Glass);
            Box(32,577,4,111,Accent);
            Text(54,591,Nav.Current.Prefecture + TEXT("  ") + Nav.Current.Municipality,24,White);
            Text(54,631,FString::Printf(TEXT("%.6f° N    %.6f° E"),Nav.Current.Latitude,Nav.Current.Longitude),18,White);
            Text(341,631,Nav.Status,18,Accent);
            Text(54,663,Nav.MapCredits()+TEXT("  localgovjp"),14,Muted);
        }
        return;
    }
    const FRideDynamics& Ride = PC->State();
    const int32 I = static_cast<int32>(Ride.Kind);
    const bool Jet = Ride.Kind == ERide::Jet;
    const double Hdg = FRotator::ClampAxis(Ride.Attitude.Yaw + 90.);
    const double Kmh = FMath::Abs(Ride.Speed)*3.6;
    const FString Speed = Kmh < 10. ? FString::Printf(TEXT("%.1f"),Kmh) : FString::Printf(TEXT("%.0f"),Kmh);
    Box(32,32,384,106,Glass);
    Box(32,32,4,106,Accent);
    Text(51,52,Names[I],21,White);
    Text(202,41,Speed,37,Accent,true);
    Text(246,58,TEXT("km/h"),16,Muted);
    Text(317,54,Jet ? FString::Printf(TEXT("%.0f m"),Ride.Position.Z) :
        (Ride.bReverse ? TEXT("後退") : TEXT("前進")),17,White);
    Box(51,92,344,1,Rule);
    Text(51,105,FString::Printf(TEXT("HDG %03d°     PITCH %+.1f°     ROLL %+.1f°"),
        FMath::RoundToInt(Hdg)%360,Ride.Attitude.Pitch,Ride.Attitude.Roll),17,Muted);
    if (Ride.Kind == ERide::Ferry)
    {
        Box(32,141,384,43,Glass);
        Text(51,153,FString::Printf(TEXT("排水体積  %.1f m³      浮力  %.2f MN"),
            Ride.DisplacedM3, Ride.BuoyancyN / 1.e6),17,White);
    }
    if (Ride.Kind == ERide::Kei)
    {
        static const TCHAR* Views[] = {TEXT("追従"),TEXT("運転席"),TEXT("ボンネット"),TEXT("バンパー")};
        Box(421,32,197,57,Glass);
        Hint(434,46,65,TEXT("R1 / C"),Views[static_cast<int32>(PC->CameraView())]);
    }
    Box(623,32,204,57,Glass);
    Hint(637,46,75,TEXT("L3 / F6"),TEXT("環境設定"));
    Box(832,32,416,57,Glass);
    Hint(849,46,31,TEXT("Y"),TEXT("選択"));
    Hint(961,46,31,TEXT("X"),TEXT("リセット"));
    Hint(1107,46,31,TEXT("B"),TEXT("自由視点"));
    if (Nav.bExploring)
    {
        Box(832,92,416,69,Glass);
        Text(849,101,Nav.Current.Prefecture+TEXT("  ")+Nav.Current.Municipality,18,White);
        Text(849,133,Nav.MapCredits(),14,Muted);
    }
    Box(32,631,1216,57,Glass);
    Hint(51,645,42,TEXT("RT"),TEXT("加速"));
    Hint(169,645,42,TEXT("LT"),TEXT("減速"));
    Box(282,646,1,27,Rule);
    Text(309,649,Hints[I],18,White);
    Box(892,646,1,27,Rule);
    Text(919,649,TEXT("右スティック  視点     R3  正面"),18,Muted);
}
