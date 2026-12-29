#include "RideGameMode.h"
#include "JapanNavigator.h"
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
    const FLinearColor White(.95f,.98f,1.f), Ink(.009f,.022f,.039f,.95f);
    const FLinearColor Muted(.54f,.67f,.75f), Mint(.16f,.92f,.67f);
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
    auto Text = [&](float L,float T,const FString& String,float Size,FLinearColor Color)
    {
        UFont* Font = GEngine->GetLargeFont();
        float TW, TH;
        GetTextSize(TEXT("Mg"),TW,TH,Font,1.f);
        FSlateFontInfo Info = Font->GetLegacySlateFontInfo();
        Info.Size = FMath::Max(8,FMath::RoundToInt(Info.Size*Size*S/FMath::Max(1.f,TH)));
        FCanvasTextItem Item(FVector2D(FMath::RoundToInt(X+L*S),FMath::RoundToInt(Y+T*S)),
            FText::FromString(String),Info,Color);
        Canvas->DrawItem(Item);
    };
    const UJapanNavigator& Nav = *PC->Navigator;
    if (Nav.bOpen)
    {
        DrawRect(FLinearColor(.003f,.008f,.016f,.69f),0,0,W,H);
        const FLinearColor Panel(.019f,.044f,.068f), Dim(.041f,.09f,.119f);
        Box(96,67,1088,586,Ink);
        Text(133,94,TEXT("地域を選択"),33,White);
        Text(949,101,Nav.bFilter ? TEXT("建物モデルありのみ") : TEXT("すべての市区町村"),19,Mint);
        auto List = [&](bool Cities,float L,float Width)
        {
            const int32 Num = Cities ? Nav.CityRows.Num() : Nav.Prefectures.Num();
            const int32 Index = Cities ? Nav.CityIndex : Nav.PrefIndex;
            const bool Active = Nav.bCities == Cities;
            Box(L,151,Width,389,Panel);
            Text(L+15,165,Cities ? TEXT("市区町村") : TEXT("都道府県"),19,Active ? Mint : White);
            Text(L+Width-89,166,FString::Printf(TEXT("%d / %d"),Num ? Index+1 : 0,Num),16,Muted);
            if (!Num) Text(L+15,214,TEXT("該当なし  •  Y / F で全件表示"),17,Muted);
            const int32 Start = FMath::Clamp(Index-4,0,FMath::Max(0,Num-9));
            for (int32 I=Start; I<FMath::Min(Num,Start+9); ++I)
            {
                const float Top = 197 + (I-Start)*37;
                const bool Chosen = I == Index;
                if (Chosen) Box(L+6,Top,Width-12,35,Active ? Mint : Dim);
                const FJapanPlace* Row = Cities ? &UJapanNavigator::Places()[Nav.CityRows[I]] : nullptr;
                Text(L+16,Top+7,Row ? Row->Municipality : Nav.Prefectures[I],19,Chosen && Active ? Ink : White);
                if (Row && Row->LOD)
                    Text(L+Width-81,Top+9,FString::Printf(TEXT("LOD%d"),Row->LOD),15,Chosen && Active ? Ink : Mint);
            }
        };
        List(false,132,230);
        List(true,373,350);
        Box(735,151,413,389,Panel);
        if (const FJapanPlace* Place = Nav.Highlighted())
        {
            Text(760,176,Place->Prefecture + TEXT("   /   ") + Place->Code,19,Muted);
            Text(760,213,Place->Municipality,29,White);
            Box(760,266,362,1,Dim);
            Text(760,293,TEXT("緯度"),18,Muted);
            Text(853,289,FString::Printf(TEXT("%.6f° N"),Place->Latitude),23,White);
            Text(760,338,TEXT("経度"),18,Muted);
            Text(853,334,FString::Printf(TEXT("%.6f° E"),Place->Longitude),23,White);
            Box(760,388,362,1,Dim);
            Text(760,413,Place->LOD ? FString::Printf(TEXT("PLATEAU 建築物  /  LOD%d"),Place->LOD)
                                    : FString(TEXT("建築物モデル未収録")),20,Place->LOD ? Mint : Muted);
            Text(760,453,TEXT("地形・航空写真を読み込みます"),17,White);
            Text(760,491,TEXT("役所付近の代表座標を使用"),16,Muted);
        }
        Text(133,562,TEXT("十字キー / ↑↓←→  選択      LB・RB / PgUp・PgDn  ページ送り      Y / F  建物で絞り込み"),17,Muted);
        Text(133,604,Nav.bCities ? TEXT("A / Enter  移動") : TEXT("A / Enter  市区町村へ"),20,Mint);
        Text(408,606,TEXT("B / Backspace  閉じる"),18,White);
        if (!Nav.Error.IsEmpty()) Text(705,606,Nav.Error,15,FLinearColor(1.f,.44f,.21f));
        else if (Nav.bExploring) Text(903,606,TEXT("X / Home  東京駅に戻る"),18,White);
        return;
    }
    if (PC->IsPlacing())
    {
        const auto& Pin = PC->Marker();
        const ERide Kind = static_cast<ERide>(PC->Highlight());
        const bool Valid = PC->PlacementError().IsEmpty();
        const FLinearColor Signal = Valid ? Mint : FLinearColor(1.f,.32f,.09f);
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
                if (Current && Visible) DrawLine(Prev.X,Prev.Y,XY.X,XY.Y,Signal,2*S);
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
        Box(32,32,493,115,Ink);
        Box(32,32,4,115,Signal);
        Text(52,44,FString(TEXT("開始地点  /  "))+Names[PC->Highlight()],25,White);
        Text(52,81,Region,18,Muted);
        Text(52,111,FString::Printf(TEXT("%.6f° N     %.6f° E"),LLH.Y,LLH.X),19,Mint);
        Box(969,32,279,84,Ink);
        Text(988,44,FString::Printf(TEXT("北 ↑      進行方向  %03d°"),FMath::RoundToInt(FRotator::ClampAxis(Pin.Yaw+90.))%360),19,White);
        const bool Raised = Kind==ERide::Train || Kind==ERide::Jet;
        Text(988,81,Raised ? FString::Printf(TEXT("地上高   %.0f m"),Pin.Clearance) :
            FString::Printf(TEXT("視点の高さ   %.0f m"),PC->MapHeight()),17,Muted);
        Box(32,567,1216,121,Ink);
        const TCHAR* Prompt = Kind==ERide::Ferry ? TEXT("航空写真や地形を確認し、広い水面を選んでください") :
            Kind==ERide::Train ? TEXT("環状線を配置  ・  十字キー上下 / PgUp・PgDn  高さ") :
            Kind==ERide::Jet ? TEXT("上空から出発  ・  十字キー上下 / PgUp・PgDn  高さ") : TEXT("道路など開けた陸地を選んでください");
        Text(53,580,Valid ? FString(Prompt) : PC->PlacementError(),20,Valid ? White : Signal);
        Text(53,622,TEXT("左スティック / WASD   移動       右スティック左右 / Q・E   向き       RT・LT / ↑↓   拡大・縮小"),17,Muted);
        Text(53,656,TEXT("A / Enter   ここから出発"),18,Valid ? Mint : Muted);
        Text(343,656,TEXT("B / Backspace   戻る"),18,White);
        if (Nav.bExploring) Text(896,659,TEXT("出典  国土交通省 PLATEAU ・ 国土地理院"),14,Muted);
        return;
    }
    if (PC->IsSelecting())
    {
        DrawRect(FLinearColor(.003f,.008f,.016f,.76f),0,0,W,H);
        Box(76,141,1128,438,Ink);
        Text(108,168,TEXT("乗り物を選択"),34,White);
        Text(989,179,TEXT("SIM REAL JAPAN"),18,Mint);
        for (int32 I=0; I<4; ++I)
        {
            const float L = 108 + I*270;
            const bool Selected = PC->Highlight() == I;
            Box(L,230,252,228,Selected ? Mint : FLinearColor(.032f,.057f,.084f));
            if (Pictures.IsValidIndex(I) && Pictures[I])
                DrawTexture(Pictures[I],X+(L+3)*S,Y+233*S,246*S,158*S,0,0,1,1,
                    Selected ? FLinearColor::White : FLinearColor(.65f,.69f,.73f),BLEND_Opaque);
            Text(L+14,409,Names[I],22,Selected ? Ink : White);
            if (!Nav.bExploring) Text(L+153,412,Routes[I],16,Selected ? Ink : Muted);
        }
        Text(110,484,Nav.bExploring ? Nav.Current.Prefecture+TEXT("  ")+Nav.Current.Municipality+TEXT("  で開始地点を選びます") : FString(Hints[PC->Highlight()]),20,White);
        Text(110,530,TEXT("←  →    選択"),18,Muted);
        Text(306,530,Nav.bExploring ? TEXT("A  /  Enter    開始地点を選択") : TEXT("A  /  Enter    既定の地点"),18,Nav.bExploring ? Mint : White);
        if (!Nav.bExploring) Text(603,530,TEXT("X  /  P    開始地点を選択"),18,Mint);
        Text(930,530,TEXT("B  /  Backspace    戻る"),18,Muted);
        return;
    }
    if (!PC->IsDriving())
    {
        Box(32,32,252,87,Ink);
        Text(48,44,TEXT("Y  /  Tab"),19,Mint);
        Text(149,44,TEXT("乗り物を選択"),18,White);
        Text(48,83,TEXT("View / M"),19,Mint);
        Text(149,83,TEXT("地域を選択"),18,White);
        if (Nav.bExploring)
        {
            Box(32,577,557,111,Ink);
            Box(32,577,4,111,Mint);
            Text(54,591,Nav.Current.Prefecture + TEXT("  ") + Nav.Current.Municipality,24,White);
            Text(54,631,FString::Printf(TEXT("%.6f° N    %.6f° E"),Nav.Current.Latitude,Nav.Current.Longitude),18,Muted);
            Text(341,631,Nav.Status,18,Mint);
            Text(54,663,TEXT("出典  国土交通省 PLATEAU ・ 国土地理院 ・ localgovjp"),14,Muted);
        }
        return;
    }
    const FRideDynamics& Ride = PC->State();
    const int32 I = static_cast<int32>(Ride.Kind);
    const bool Jet = Ride.Kind == ERide::Jet;
    const double Hdg = FRotator::ClampAxis(Ride.Attitude.Yaw + 90.);
    Box(32,32,392,89,Ink);
    Box(32,32,4,89,Mint);
    Text(51,44,Names[I],20,White);
    const double Kmh = FMath::Abs(Ride.Speed)*3.6;
    const FString Speed = Kmh < 10. ? FString::Printf(TEXT("%.1f km/h"),Kmh) : FString::Printf(TEXT("%.0f km/h"),Kmh);
    Text(193,42,Speed,24,Mint);
    Text(326,47,Jet ? FString::Printf(TEXT("%.0f m"),Ride.Position.Z) :
        (Ride.bReverse ? TEXT("後退") : TEXT("前進")),16,White);
    Text(51,85,FString::Printf(TEXT("HDG %03d°     PITCH %+.1f°     ROLL %+.1f°"),
        FMath::RoundToInt(Hdg)%360,Ride.Attitude.Pitch,Ride.Attitude.Roll),17,Muted);
    if (Ride.Kind == ERide::Ferry)
    {
        Box(32,125,392,43,Ink);
        Text(51,137,FString::Printf(TEXT("排水体積  %.1f m³      浮力  %.2f MN"),
            Ride.DisplacedM3, Ride.BuoyancyN / 1.e6),17,White);
    }
    Box(876,32,372,46,Ink);
    Text(893,45,TEXT("Y  選択      X  リセット      B  自由視点"),18,White);
    if (Nav.bExploring)
    {
        Box(876,81,372,66,Ink);
        Text(893,90,Nav.Current.Prefecture+TEXT("  ")+Nav.Current.Municipality,18,Mint);
        Text(893,121,TEXT("出典  国土交通省 PLATEAU ・ 国土地理院"),14,Muted);
    }
    Box(32,642,1216,46,Ink);
    Text(51,655,TEXT("RT  加速     LT  減速"),18,Mint);
    Text(302,655,Hints[I],18,White);
    Text(913,655,TEXT("右スティック  視点     R3  正面"),18,Muted);
}
