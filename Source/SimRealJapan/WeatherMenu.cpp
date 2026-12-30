#include "WeatherMenu.h"
#include "RideGameMode.h"
#include "LiveWeatherSubsystem.h"
#include "DynamicWeatherSubsystem.h"

namespace WeatherMenu
{
static const TCHAR* const Names[]={TEXT("快晴"),TEXT("晴れ"),TEXT("晴れ時々曇り"),TEXT("曇り"),TEXT("厚い雲"),
    TEXT("霧雨"),TEXT("雨"),TEXT("豪雨"),TEXT("雷雨"),TEXT("霧"),TEXT("濃霧"),TEXT("雪"),TEXT("大雪"),TEXT("吹雪"),TEXT("砂嵐")};
static_assert(UE_ARRAY_COUNT(Names)==ULiveWeatherSubsystem::PresetCount);
static const TCHAR* const Quality[]={TEXT("Low"),TEXT("Medium"),TEXT("High"),TEXT("Epic"),TEXT("Cinematic")};

static void Options(ULiveWeatherSubsystem& Live,int Page,int Row,int Delta,FRow Display)
{
    auto S=Live.Settings;
    auto& M=S.Manual;
    int Index=0;
    auto Item=[&](const TCHAR* Name,const FString& Value)
    {
        if (Row<0) Display(Index,Name,Value);
        return Index++==Row;
    };
    auto Toggle=[&](const TCHAR* Name,bool& V)
    {
        if (Item(Name,V ? TEXT("ON") : TEXT("OFF"))) V=!V;
    };
    auto Number=[&](const TCHAR* Name,float& V,float Step,float Min,float Max,int Digits,const TCHAR* Unit)
    {
        if (Item(Name,FString::Printf(TEXT("%.*f %s"),Digits,V,Unit))) V=FMath::Clamp(V+Step*Delta,Min,Max);
    };
    auto Percent=[&](const TCHAR* Name,float& V)
    {
        if (Item(Name,FString::Printf(TEXT("%.0f %%"),V*100))) V=FMath::Clamp(V+Delta*.05f,0.f,1.f);
    };
    const bool Adjust=Row>=0;
    if (Page==0)
    {
        Toggle(TEXT("現在地の天候"),S.bLiveWeather);
        Toggle(TEXT("現在時刻に合わせる"),S.bRealClock);
        Toggle(TEXT("現在地の波浪"),S.bLiveWaves);
        if (Item(TEXT("取得間隔"),FString::Printf(TEXT("%d 秒"),S.RefreshSeconds)))
            S.RefreshSeconds=FMath::Clamp(S.RefreshSeconds+Delta*60,300,86400);
        Number(TEXT("天候の遷移時間"),S.BlendSeconds,1,0,600,1,TEXT("秒"));
        if (Item(TEXT("最新データを取得"),TEXT("実行")))
        {
            Live.FileStatus=Live.RefreshNow() ? TEXT("更新を予約しました  ・  最短間隔 30 秒") : TEXT("同期と現在地を確認してください");
            return;
        }
        if (Item(TEXT("ファイルに保存"),TEXT("F5 / X"))) { Live.SaveSettings(); return; }
        if (Item(TEXT("ファイルから読込"),TEXT("F9 / Y"))) { Live.LoadSettings(); return; }
    }
    else if (Page==1)
    {
        if (Item(TEXT("プリセットを選ぶ"),Live.PresetIndex==INDEX_NONE ? TEXT("カスタム") : Names[Live.PresetIndex]))
        {
            const int Count=UE_ARRAY_COUNT(Names);
            const int Selected=Live.PresetIndex==INDEX_NONE && Delta<0 ? Count-1 : (Live.PresetIndex+Delta+Count)%Count;
            if (!Live.ChoosePreset(Selected)) Live.FileStatus=TEXT("プリセットを読み込めません");
            return;
        }
        Percent(TEXT("雲量"),M.CloudCoverage);
        Number(TEXT("気温"),M.TemperatureC,1,-100,80,1,TEXT("°C"));
        Number(TEXT("雨量"),M.RainRateMMPerHour,1,0,500,1,TEXT("mm/h"));
        Number(TEXT("降雪量"),M.SnowRateMMPerHour,1,0,500,1,TEXT("mm/h"));
        float Speed=M.WindVelocityMPS.Size2D();
        const float From=FRotator::ClampAxis(FMath::RadiansToDegrees(FMath::Atan2(-M.WindVelocityMPS.X,M.WindVelocityMPS.Y)));
        Number(TEXT("風速"),Speed,1,0,150,1,TEXT("m/s"));
        const bool Rotate=Item(TEXT("風向  ・  吹いてくる方位"),FString::Printf(TEXT("%.0f°"),From));
        if (Rotate || Row==5)
        {
            const double Angle=FMath::DegreesToRadians(From+(Rotate ? Delta*15.f : 0.f));
            M.WindVelocityMPS.X=-FMath::Sin(Angle)*Speed;
            M.WindVelocityMPS.Y=FMath::Cos(Angle)*Speed;
        }
        Number(TEXT("視程"),M.VisibilityM,M.VisibilityM<=1000 && Delta<0 ? 100 : M.VisibilityM<1000 ? 100 : 1000,10,500000,0,TEXT("m"));
        Number(TEXT("落雷頻度"),M.LightningRatePerMinute,1,0,120,1,TEXT("回/分"));
        if (Adjust) S.bLiveWeather=false;
    }
    else if (Page==2)
    {
        Toggle(TEXT("現在時刻に合わせる"),S.bRealClock);
        if (Item(TEXT("開始日  ・  現地"),S.Midnight().ToString(TEXT("%Y/%m/%d"))))
            S.SetDay(S.Midnight()+FTimespan::FromDays(Delta));
        if (Item(TEXT("開始時刻  ・  現地"),FString::Printf(TEXT("%02d:%02d"),int(S.LocalHour),int(S.LocalHour*60)%60)))
            S.LocalHour=FMath::Fmod(S.LocalHour+24+Delta*.25f,24.f);
        Number(TEXT("時間倍率"),S.TimeScale,1,0,3600,1,TEXT("倍"));
        Toggle(TEXT("現在地の波浪"),S.bLiveWaves);
        Number(TEXT("有義波高  Hs"),S.WaveHeightM,.1f,0,30,2,TEXT("m"));
        Number(TEXT("ピーク周期  Tp"),S.PeakPeriodS,.5f,1,25,1,TEXT("秒"));
        if (Item(TEXT("波の来る方位"),FString::Printf(TEXT("%.0f°"),S.WaveFromDegrees)))
            S.WaveFromDegrees=FRotator::ClampAxis(S.WaveFromDegrees+Delta*15.f);
        if (Row>=1 && Row<=3) S.bRealClock=false;
        if (Row>=5) S.bLiveWaves=false;
    }
    else
    {
        if (Item(TEXT("描画品質"),Quality[int(S.Quality)]))
            S.Quality=EWeatherQuality((int(S.Quality)+Delta+5)%5);
        Percent(TEXT("上層の巻雲"),S.UpperCoverage);
        Toggle(TEXT("レンズの雨滴"),S.bLensDrops);
        Toggle(TEXT("屋根の遮蔽  ・  High 以上"),S.bShelter);
        Percent(TEXT("雲の密度"),M.CloudDensity);
        Number(TEXT("雲底高度"),M.CloudBaseHeightM,100,0,30000,0,TEXT("m"));
        Number(TEXT("雲の厚さ"),M.CloudThicknessM,100,50,30000,0,TEXT("m"));
        Percent(TEXT("雲の侵食"),M.CloudErosion);
        if (Row>=4) S.bLiveWeather=false;
    }
    check(Index==Counts[Page]);
    if (Adjust && !Live.ApplySettings(S)) Live.FileStatus=TEXT("範囲外の設定です");
}

void Show(ULiveWeatherSubsystem& Live,int32 Page,FRow Display)
{
    Options(Live,Page,-1,0,Display);
}
}

bool ARideController::HandleWeatherInput(float DeltaTime)
{
    auto Press=[&](FKey Pad,FKey Key) { return WasInputKeyJustPressed(Pad) || WasInputKeyJustPressed(Key); };
    if (Press(EKeys::Gamepad_LeftThumbstick,EKeys::F6) ||
        (bWeatherOpen && Press(EKeys::Gamepad_FaceButton_Right,EKeys::BackSpace)))
    {
        bWeatherOpen=!bWeatherOpen;
        bMenu=false;
        if (!IsDriving()) SetFreeInput(!bWeatherOpen);
        ListDirection=0;
        return true;
    }
    if (!bWeatherOpen) return false;
    auto* Live=GetWorld()->GetSubsystem<ULiveWeatherSubsystem>();
    if (!Live) return true;
    if (Press(EKeys::Gamepad_FaceButton_Left,EKeys::F5)) { Live->SaveSettings(); return true; }
    if (Press(EKeys::Gamepad_FaceButton_Top,EKeys::F9)) { Live->LoadSettings(); return true; }
    const int PageDir=int(Press(EKeys::Gamepad_RightShoulder,EKeys::PageDown))-int(Press(EKeys::Gamepad_LeftShoulder,EKeys::PageUp));
    if (PageDir)
    {
        constexpr int N=UE_ARRAY_COUNT(WeatherMenu::Tabs);
        WeatherPage=(WeatherPage+N+PageDir)%N;
        WeatherRow=0;
        ListDirection=0;
        return true;
    }
    auto Held=[&](FKey Pad,FKey Key) { return int(IsInputKeyDown(Pad) || IsInputKeyDown(Key)); };
    const int Y=Held(EKeys::Gamepad_DPad_Down,EKeys::Down)-Held(EKeys::Gamepad_DPad_Up,EKeys::Up);
    const int X=Held(EKeys::Gamepad_DPad_Right,EKeys::Right)-Held(EKeys::Gamepad_DPad_Left,EKeys::Left);
    const int Direction=Y ? Y : X*2;
    ListRepeat-=DeltaTime;
    const bool Fire=Direction && (ListDirection!=Direction || ListRepeat<=0);
    if (Fire) ListRepeat=ListDirection==Direction ? .115 : .40;
    ListDirection=Direction;
    if (Fire && Y)
    {
        const int N=WeatherMenu::Counts[WeatherPage];
        WeatherRow=(WeatherRow+Y+N)%N;
    }
    else if (Press(EKeys::Gamepad_FaceButton_Bottom,EKeys::Enter) ||
        (Fire && X && (WeatherPage!=0 || WeatherRow<5)))
    {
        WeatherMenu::Options(*Live,WeatherPage,WeatherRow,X ? X : 1,[](int,const TCHAR*,const FString&){});
    }
    return true;
}
