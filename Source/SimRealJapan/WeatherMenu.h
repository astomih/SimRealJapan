#pragma once
#include "CoreMinimal.h"

class ULiveWeatherSubsystem;

namespace WeatherMenu
{
    inline const TCHAR* const Tabs[]={TEXT("同期"),TEXT("手動天候"),TEXT("時刻・波浪"),TEXT("描画")};
    inline constexpr int Counts[]={8,9,8,8};
    using FRow=TFunctionRef<void(int32,const TCHAR*,const FString&)>;
    void Show(ULiveWeatherSubsystem& Live,int32 Page,FRow Display);
}
