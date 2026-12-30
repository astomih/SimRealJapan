#include "LiveWeatherSubsystem.h"
#include "DynamicWeatherSubsystem.h"
#include "EngineUtils.h"
#include "WaterActor.h"


FString ULiveWeatherSubsystem::SettingsPath() const
{
#if WITH_DEV_AUTOMATION_TESTS
    if (FParse::Param(FCommandLine::Get(),TEXT("TestWeatherMenu")))
        return FPaths::ProjectSavedDir()/TEXT("Automation/WeatherSettings.json");
#endif
    return FPaths::ProjectSavedDir()/TEXT("Config/WeatherSettings.json");
}

void ULiveWeatherSubsystem::StartSettings()
{
    bStarted=true;
    Settings.bLiveWeather=bEnabled;
    Settings.bLiveWaves=bEnabled && bSyncWaves;
    Settings.RefreshSeconds=FMath::Clamp(RefreshSeconds,300,86400);
    SkyActor=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()->GetWeatherActor();
    if (auto* A=SkyActor.Get())
    {
        Settings.Manual=A->GetWeatherState();
        const FDateTime Local=A->Time->Clock.DateTimeUTC+FTimespan::FromHours(A->Time->Location.TimeZoneOffsetHours);
        Settings.SetDay(Local);
        Settings.LocalHour=Local.GetHour()+Local.GetMinute()/60.f;
        Settings.Quality=A->Quality;
        Settings.bLensDrops=A->bLensDrops;
        Settings.bShelter=A->Precipitation->bCaptureShelter;
        Settings.UpperCoverage=A->Cloud->UpperCoverage;
    }
    for (TActorIterator<AWaterActor> It(GetWorld()); It; ++It)
    {
        Settings.WaveHeightM=It->SeaState.Hs;
        Settings.PeakPeriodS=It->SeaState.Tp;
        Settings.WaveFromDegrees=FRotator::ClampAxis(It->SeaState.FromDegrees);
        break;
    }
    if (FPaths::FileExists(SettingsPath()))
    {
        const bool Loaded=Settings.Load(SettingsPath());
        FileStatus=Loaded ? TEXT("保存した設定を復元しました") : TEXT("読込失敗  ・  初期設定を使用中");
        UE_LOG(LogTemp,Display,TEXT("Weather settings loaded=%d live=%d waves=%d clock=%d"),Loaded,
            Settings.bLiveWeather,Settings.bLiveWaves,Settings.bRealClock);
    }
    else SaveSettings();
    MatchPreset();
    NextPoll=0;
}

bool ULiveWeatherSubsystem::SaveSettings()
{
    const bool OK=Settings.Save(SettingsPath());
    FileStatus=OK ? TEXT("設定を保存しました") : TEXT("保存できませんでした");
    if (OK) bDirty=false;
    return OK;
}

bool ULiveWeatherSubsystem::LoadSettings()
{
    FRuntimeWeatherSettings Loaded;
    if (!Loaded.Load(SettingsPath()) || !Commit(Loaded,nullptr,true))
    {
        FileStatus=TEXT("読込失敗  ・  現在の設定を維持");
        return false;
    }
    FileStatus=TEXT("設定を読み込みました");
    bDirty=false;
    return true;
}

bool ULiveWeatherSubsystem::ApplySettings(const FRuntimeWeatherSettings& Value)
{
    return Commit(Value,nullptr,false);
}

void ULiveWeatherSubsystem::MatchPreset()
{
    PresetIndex=Presets.IndexOfByPredicate([this](const UWeatherPreset* P)
    {
        return P && FWeatherState::StaticStruct()->CompareScriptStruct(&Settings.Manual,&P->State,0);
    });
}

bool ULiveWeatherSubsystem::Commit(const FRuntimeWeatherSettings& Value,UWeatherPreset* Preset,bool bReload)
{
    if (!Value.IsValid()) return false;
    if (!bStarted) StartSettings();
    const auto Old=Settings;
    Settings=Value;
    const bool LiveChanged=Old.bLiveWeather!=Value.bLiveWeather;
    const bool WavesChanged=Old.bLiveWaves!=Value.bLiveWaves;
    if (LiveChanged || WavesChanged)
    {
        CancelRequests();
        NextFetch=FMath::Max(FPlatformTime::Seconds(),LastFetch+30.);
        if (LiveChanged) { Weather={}; bWeatherError=false; }
        if (WavesChanged) { Waves={}; bWaveError=false; }
        NextPoll=0;
    }
    else if (Value.RefreshSeconds!=Old.RefreshSeconds) NextFetch=LastFetch+Value.RefreshSeconds;
    if (WavesChanged || (!Value.bLiveWaves && (Old.WaveHeightM!=Value.WaveHeightM ||
        Old.PeakPeriodS!=Value.PeakPeriodS || Old.WaveFromDegrees!=Value.WaveFromDegrees))) SetManualWaves();
    const bool ClockChanged=Old.bRealClock!=Value.bRealClock || Value.LocalHour!=Old.LocalHour || Value.LocalDate!=Old.LocalDate;
    const bool ManualChanged=!FWeatherState::StaticStruct()->CompareScriptStruct(&Old.Manual,&Value.Manual,0);
    if (ManualChanged || bReload) MatchPreset();
    const bool UsePreset=Preset && SkyActor.IsValid();
    const bool Update=bReload || LiveChanged || (!Value.bLiveWeather && ManualChanged);
    ConfigureActor(ClockChanged || bReload,!UsePreset && Update,bReload || !LiveChanged);
    if (UsePreset) SkyActor->SetWeatherPreset(Preset,Settings.BlendSeconds);
    bDirty=true;
    FileStatus=TEXT("変更を適用しました");
    return true;
}

bool ULiveWeatherSubsystem::RefreshNow()
{
    if (!bHaveOrigin || (!Settings.bLiveWeather && !Settings.bLiveWaves)) return false;
    if (!Requests.IsEmpty()) return true;
    NextPoll=0;
    NextFetch=FMath::Max(FPlatformTime::Seconds(),LastFetch+30.);
    return true;
}

bool ULiveWeatherSubsystem::ChoosePreset(int32 Index)
{
    if (!Presets.IsValidIndex(Index) || !Presets[Index]) return false;
    auto Value=Settings;
    Value.bLiveWeather=false;
    Value.Manual=Presets[Index]->State;
    return Commit(Value,Presets[Index],false);
}

void ULiveWeatherSubsystem::ConfigureActor(bool bClock,bool bState,bool bInstant)
{
    if (auto* A=SkyActor.Get())
    {
        A->Quality=Settings.Quality;
        A->Cloud->UpperCoverage=Settings.UpperCoverage;
        A->bLensDrops=Settings.bLensDrops;
        A->Precipitation->bCaptureShelter=Settings.bShelter;
        if (bHaveOrigin)
        {
            auto Location=A->Time->Location;
            Location.Longitude=Origin.X;
            Location.Latitude=Origin.Y;
            A->SetLocation(Location);
        }
        A->SetTimeScale(Settings.bRealClock ? 1.f : Settings.TimeScale);
        if (bClock)
        {
            if (Settings.bRealClock) A->SetDateTime(FDateTime::UtcNow());
            else A->SetDateTime(Settings.Midnight()+FTimespan::FromHours(Settings.LocalHour-A->Time->Location.TimeZoneOffsetHours));
        }
        A->RefreshWeather();
    }
    if (bState) UpdateSky(bInstant);
}

FWeatherState ULiveWeatherSubsystem::FromReport(const FLocalWeather& Data)
{
    FWeatherState State;
    const double Bearing=FMath::DegreesToRadians(Data.WindFromDegrees);
    State.WindVelocityMPS=FVector(-FMath::Sin(Bearing),FMath::Cos(Bearing),0)*Data.WindSpeedMS;
    State.TemperatureC=Data.TemperatureC;
    const int32 Code=Data.WeatherCode;
    const bool Snow=Data.TemperatureC<=1 || (Code>=71 && Code<=77) || Code==85 || Code==86;
    const bool Fog=Code==45 || Code==48;
    const bool Thunder=Code>=95;
    const float Rate=Data.PrecipitationMmPerHour;
    State.RainRateMMPerHour=Snow ? 0 : Rate;
    State.SnowRateMMPerHour=Snow ? Rate : 0;
    State.CloudCoverage=FMath::Max(Data.CloudPercent*.01f,Rate>0 ? .7f : 0.f);
    State.CloudType=Thunder ? EWeatherCloudType::Cumulonimbus : Rate>0 ? EWeatherCloudType::Nimbostratus :
        State.CloudCoverage>.75f ? EWeatherCloudType::Stratus : EWeatherCloudType::Cumulus;
    State.CloudDensity=.5f+.5f*State.CloudCoverage;
    State.CloudBaseHeightM=Rate>0 ? 850 : 1500;
    State.CloudThicknessM=Thunder ? 7000 : Rate>0 ? 3200 : 2000;
    State.VisibilityM=Fog ? 400.f : FMath::Max(300.f,40000.f/(1.f+Rate*.6f));
    State.LightningRatePerMinute=Thunder ? 3.f : 0.f;
    State.RelativeHumidity=Fog || Rate>0 ? .95f : .5f+.3f*State.CloudCoverage;
    State.Normalize();
    return State;
}

void ULiveWeatherSubsystem::UpdateSky(bool bInstant)
{
    const bool Live=Settings.bLiveWeather && Weather.bValid;
    const auto State=Live ? FromReport(Weather) : Settings.Manual;
    if (auto* A=SkyActor.Get())
    {
        // 同一 World の空と降水は DynamicWeather だけで描画する。
        A->SetWeatherState(State,bInstant ? 0.f : Settings.BlendSeconds);
        if (Live) A->Source=Weather.ObservationUTC.GetTicks()>0 ? EWeatherSource::Observation : EWeatherSource::Forecast;
    }
    else
    {
        // 従来のマップ向けに描画中だけ手動値を渡す。
        const FLocalWeather Saved=Weather;
        if (!Live && !Settings.bLiveWeather)
        {
            Weather.bValid=true;
            Weather.CloudPercent=State.CloudCoverage*100;
            Weather.TemperatureC=State.TemperatureC;
            Weather.WindSpeedMS=State.WindVelocityMPS.Size2D();
            Weather.WindFromDegrees=FMath::RadiansToDegrees(FMath::Atan2(-State.WindVelocityMPS.X,State.WindVelocityMPS.Y));
            Weather.PrecipitationMmPerHour=State.RainRateMMPerHour+State.SnowRateMMPerHour;
            Weather.WeatherCode=State.SnowRateMMPerHour>0 ? 71 : State.VisibilityM<1000 ? 45 : 0;
            Weather.bIsDay=Settings.LocalHour>=6 && Settings.LocalHour<18;
        }
        ApplySky();
        Weather=Saved;
    }
}

void ULiveWeatherSubsystem::SetManualWaves()
{
    FLocalWaves Sea;
    Sea.HsMeters=Settings.WaveHeightM;
    Sea.TpSeconds=Settings.PeakPeriodS;
    Sea.FromDegrees=Settings.WaveFromDegrees;
    ApplyWaves(Sea);
}

FString ULiveWeatherSubsystem::SyncStatus() const
{
    if (!Settings.bLiveWeather) return TEXT("手動設定");
    if (!bHaveOrigin) return TEXT("Cesium 原点を待機中");
    if (bWeatherError) return Weather.bValid ? TEXT("取得失敗  ・  前回値を維持") : TEXT("取得失敗  ・  手動値を使用中");
    if (PendingWeather>0 && !Requests.IsEmpty()) return TEXT("気象データを取得中");
    if (!Weather.bValid) return TEXT("次の取得を待機中");
    const bool Obs=Weather.ObservationUTC.GetTicks()>0;
    return (Obs ? Weather.AmedasStation : FString(TEXT("Open-Meteo"))) + TEXT("   ") +
        (Obs ? Weather.ObservationUTC : Weather.ModelUTC).ToString(TEXT("%m/%d %H:%M UTC"));
}

FString ULiveWeatherSubsystem::WaveStatus() const
{
    if (!Settings.bLiveWaves) return TEXT("手動設定");
    if (bWaveError) return Waves.bValid ? TEXT("取得失敗  ・  前回値を維持") : TEXT("取得失敗  ・  手動値を使用中");
    if (!Waves.bValid) return TEXT("海況データを待機中");
    return TEXT("ECMWF   ")+Waves.ModelUTC.ToString(TEXT("%m/%d %H:%M UTC"));
}
