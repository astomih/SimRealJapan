#include "RideGameMode.h"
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
            Text(L+153,412,Routes[I],16,Selected ? Ink : Muted);
        }
        Text(110,484,Hints[PC->Highlight()],20,White);
        Text(110,530,TEXT("←  →    選択"),18,Muted);
        Text(320,530,TEXT("A  /  Enter    決定"),18,Mint);
        Text(590,530,TEXT("B  /  Backspace    戻る"),18,Muted);
        return;
    }
    if (!PC->IsDriving())
    {
        Box(32,32,252,47,Ink);
        Text(48,44,TEXT("Y  /  Tab"),19,Mint);
        Text(149,44,TEXT("乗り物を選択"),18,White);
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
    Box(32,642,1216,46,Ink);
    Text(51,655,TEXT("RT  加速     LT  減速"),18,Mint);
    Text(302,655,Hints[I],18,White);
    Text(913,655,TEXT("右スティック  視点     R3  正面"),18,Muted);
}
