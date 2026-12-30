#include "LiveWeatherSubsystem.h"

#include "CesiumGeoreference.h"
#include "DynamicWeatherSubsystem.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "WaterActor.h"
#include "WeatherData.h"

DEFINE_LOG_CATEGORY_STATIC(LogLiveWeather, Log, All);

ULiveWeatherSubsystem::ULiveWeatherSubsystem()
{
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    DropMesh = Sphere.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Game/Weather/M_Precipitation.M_Precipitation"));
    DropMaterial = Material.Object;
    for (const TCHAR* Name : {TEXT("Clear"),TEXT("Sunny"),TEXT("PartlyCloudy"),TEXT("Cloudy"),TEXT("Overcast"),
        TEXT("Drizzle"),TEXT("Rain"),TEXT("HeavyRain"),TEXT("Thunderstorm"),TEXT("Fog"),TEXT("DenseFog"),
        TEXT("Snow"),TEXT("HeavySnow"),TEXT("Blizzard"),TEXT("Sandstorm")})
    {
        const FString Path=FString::Printf(TEXT("/DynamicWeather/Presets/WP_%s.WP_%s"),Name,Name);
        ConstructorHelpers::FObjectFinder<UWeatherPreset> Preset(*Path);
        Presets.Add(Preset.Object);
    }
}

bool ULiveWeatherSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId ULiveWeatherSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(ULiveWeatherSubsystem, STATGROUP_Tickables);
}

void ULiveWeatherSubsystem::CancelRequests()
{
    for (const FRequest& Request : Requests)
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->CancelRequest();
    }
    Requests.Reset();
    PendingWeather=0;
}

void ULiveWeatherSubsystem::Deinitialize()
{
    CancelRequests();
    Super::Deinitialize();
}

static bool FindOrigin(UWorld* World, FVector2D& Position)
{
    ACesiumGeoreference* Geo = nullptr;
    for (TActorIterator<ACesiumGeoreference> It(World); It; ++It)
    {
        if (!Geo) Geo = *It;
        if (It->ActorHasTag(TEXT("DEFAULT_GEOREFERENCE")))
        {
            Geo = *It;
            break;
        }
    }
    if (!Geo || Geo->GetOriginPlacement() != EOriginPlacement::CartographicOrigin) return false;
    const FVector LLH = Geo->GetOriginLongitudeLatitudeHeight();
    Position = FVector2D(LLH.X, LLH.Y);
    return FMath::Abs(LLH.X) <= 180 && FMath::Abs(LLH.Y) <= 90;
}

void ULiveWeatherSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    if (!GetWorld()->HasBegunPlay() || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    const bool Initial=!bStarted;
    if (Initial) StartSettings();
    if (!SkyActor.IsValid()) TickPrecipitation(DeltaTime);
    const double Now=FPlatformTime::Seconds();
    if (Now<NextPoll) return;
    NextPoll=Now+1;
    FVector2D Position;
    const bool Found=FindOrigin(GetWorld(),Position);
    const bool Moved=Found!=bHaveOrigin || (Found && WeatherData::DistanceKm(Origin,Position)>=1.);
    if (Moved)
    {
        CancelRequests();
        Weather={};
        Waves={};
        bWeatherError=bWaveError=false;
        bHaveOrigin=Found;
        if (Found) Origin=Position;
        NextFetch=FMath::Max(Now,LastFetch+30.);
        AppliedWater.Reset();
    }
    auto* Active=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()->GetWeatherActor();
    if (Initial || Moved || Active!=SkyActor.Get())
    {
        SkyActor=Active;
        ConfigureActor(true,true,true);
    }
    if (Active && Settings.bRealClock && Now>=NextClockSync)
    {
        const FDateTime UTC=FDateTime::UtcNow();
        if (FMath::Abs((UTC-Active->Time->Clock.DateTimeUTC).GetTotalSeconds())>2.) Active->SetDateTime(UTC);
        NextClockSync=Now+60.;
    }
    if (!AppliedWater.IsValid())
    {
        if (Settings.bLiveWaves && Waves.bValid) ApplyWaves(Waves);
        else SetManualWaves();
    }
    if (Found && (Settings.bLiveWeather || Settings.bLiveWaves) && Now>=NextFetch && Requests.IsEmpty())
    {
        LastFetch=Now;
        NextFetch=Now+Settings.RefreshSeconds;
        Fetch();
    }
}

void ULiveWeatherSubsystem::Get(const FString& Url, TFunction<void(const FString&)> Callback)
{
    FRequest Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(Url);
    Request->SetVerb(TEXT("GET"));
    Request->SetTimeout(15);
    Requests.Add(Request);
    Request->OnProcessRequestComplete().BindWeakLambda(this,
        [this, Callback](FHttpRequestPtr Req, FHttpResponsePtr Response, bool bSuccess)
        {
            if (!Requests.RemoveSingleSwap(Req)) return;
            FVector2D Position;
            if (!FindOrigin(GetWorld(), Position) || WeatherData::DistanceKm(Origin, Position) >= 1.0)
            {
                NextPoll = 0;
                NextFetch = LastFetch + 30;
                return;
            }
            const int32 Code = Response ? Response->GetResponseCode() : 0;
            const bool bOk = bSuccess && Code == 200;
            if (!bOk) UE_LOG(LogLiveWeather, Warning, TEXT("Request failed (%d): %s"), Code, *Req->GetURL().Left(45));
            Callback(bOk ? Response->GetContentAsString() : FString());
        });
    if (!Request->ProcessRequest() && Requests.RemoveSingleSwap(Request)) Callback(FString());
}

void ULiveWeatherSubsystem::Fetch()
{
    UE_LOG(LogLiveWeather, Display, TEXT("Cesium origin lat=%.4f lon=%.4f"), Origin.Y, Origin.X);
    if (!Settings.bLiveWeather)
    {
        if (Settings.bLiveWaves) FetchWaves(false);
        return;
    }
    Forecast = {};
    Observation = {};
    const bool bJapan = Origin.X >= 120 && Origin.X <= 155 && Origin.Y >= 19 && Origin.Y <= 47;
    PendingWeather = bJapan ? 2 : 1;
    Get(FString::Printf(TEXT("https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f")
        TEXT("&current=temperature_2m,cloud_cover,precipitation,is_day,weather_code,wind_speed_10m,wind_direction_10m")
        TEXT("&wind_speed_unit=ms&timeformat=unixtime%s"), Origin.Y, Origin.X, bJapan ? TEXT("&models=jma_seamless") : TEXT("")),
        [this](const FString& Body)
        {
            Forecast = WeatherData::ParseForecast(Body);
            FinishWeather();
        });
    if (bJapan) FetchAmedas();
    if (Settings.bLiveWaves) FetchWaves(false);
}

void ULiveWeatherSubsystem::FetchAmedas()
{
    if (!StationTable)
    {
        Get(TEXT("https://www.jma.go.jp/bosai/amedas/const/amedastable.json"), [this](const FString& Body)
        {
            StationTable = WeatherData::ParseObject(Body);
            if (StationTable) FetchAmedas();
            else FinishWeather();
        });
        return;
    }
    Get(TEXT("https://www.jma.go.jp/bosai/amedas/data/latest_time.txt"), [this](const FString& Body)
    {
        FDateTime UTC;
        if (!FDateTime::ParseIso8601(*Body.TrimStartAndEnd(), UTC) || !WeatherData::IsRecent(UTC))
        {
            FinishWeather();
            return;
        }
        // JMA names its national snapshots by the observation time in JST.
        const FString Stamp = (UTC + FTimespan::FromHours(9)).ToString(TEXT("%Y%m%d%H%M00"));
        Get(TEXT("https://www.jma.go.jp/bosai/amedas/data/map/") + Stamp + TEXT(".json"),
            [this, UTC](const FString& Map)
            {
                Observation = WeatherData::NearestStation(StationTable, WeatherData::ParseObject(Map), Origin, UTC);
                FinishWeather();
            });
    });
}

void ULiveWeatherSubsystem::FinishWeather()
{
    if (--PendingWeather > 0) return;
    bWeatherError=!Observation.bValid && !Forecast.bValid;
    if (bWeatherError)
    {
        UE_LOG(LogLiveWeather, Warning, TEXT("No current weather. Keeping previous settings."));
        NextFetch = FMath::Min(NextFetch, FPlatformTime::Seconds() + 120);
        return;
    }
    Weather = Observation.bValid ? Observation : Forecast;
    if (Forecast.bValid)
    {
        Weather.CloudPercent = Forecast.CloudPercent;
        Weather.WeatherCode = Forecast.WeatherCode;
        Weather.bIsDay = Forecast.bIsDay;
        Weather.ModelUTC = Forecast.ModelUTC;
    }
    else
    {
        const int32 Hour = (Observation.ObservationUTC + FTimespan::FromHours(9)).GetHour();
        Weather.bIsDay = Hour >= 6 && Hour < 18;
        Weather.CloudPercent = Weather.PrecipitationMmPerHour > 0 ? 100 : 0;
    }
    UpdateSky(false);
    UE_LOG(LogLiveWeather, Display, TEXT("Weather %s: %.1f C, wind %.1f m/s from %.1f, rain/snow %.1f mm/h, cloud %.0f%%, code %d, day %d"),
        Observation.bValid ? *Weather.AmedasStation : TEXT("Open-Meteo"), Weather.TemperatureC,
        Weather.WindSpeedMS, Weather.WindFromDegrees, Weather.PrecipitationMmPerHour,
        Weather.CloudPercent, Weather.WeatherCode, Weather.bIsDay);
}

void ULiveWeatherSubsystem::FetchWaves(bool bSearchNearby)
{
    FString Latitudes, Longitudes;
    if (bSearchNearby)
    {
        // Inland cells can be null even with sea selection. Batch eight samples in a single request.
        for (int32 I = 0; I < 8; ++I)
        {
            const double Angle = I * UE_DOUBLE_PI / 4;
            const double Lat = FMath::Clamp(Origin.Y + 0.45 * FMath::Cos(Angle), -90., 90.);
            const double Lon = FRotator::NormalizeAxis(Origin.X + 0.45 * FMath::Sin(Angle)
                / FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(Origin.Y))));
            Latitudes += FString::Printf(TEXT("%s%.4f"), I ? TEXT(",") : TEXT(""), Lat);
            Longitudes += FString::Printf(TEXT("%s%.4f"), I ? TEXT(",") : TEXT(""), Lon);
        }
    }
    else
    {
        Latitudes = FString::Printf(TEXT("%.4f"), Origin.Y);
        Longitudes = FString::Printf(TEXT("%.4f"), Origin.X);
    }
    Get(FString::Printf(TEXT("https://marine-api.open-meteo.com/v1/marine?latitude=%s&longitude=%s")
        TEXT("&current=wave_height,wave_peak_period,wave_direction&cell_selection=sea&models=ecmwf_wam&timeformat=unixtime"),
        *Latitudes, *Longitudes), [this, bSearchNearby](const FString& Body)
        {
            const FLocalWaves Data = WeatherData::ParseWaves(Body, Origin);
            if (Data.bValid)
            {
                bWaveError=false;
                Waves = Data;
                UE_LOG(LogLiveWeather, Display, TEXT("ECMWF sea cell %.4f, %.4f at %s UTC"),
                    Waves.Latitude, Waves.Longitude, *Waves.ModelUTC.ToString());
                ApplyWaves(Waves);
            }
            else if (!bSearchNearby && !Body.IsEmpty()) FetchWaves(true);
            else
            {
                bWaveError=true;
                UE_LOG(LogLiveWeather, Warning, TEXT("No valid sea cell within 80 km. Keeping previous waves."));
                if (Body.IsEmpty()) NextFetch = FMath::Min(NextFetch, FPlatformTime::Seconds() + 120);
            }
        });
}

void ULiveWeatherSubsystem::ApplyWaves(const FLocalWaves& State)
{
    for (TActorIterator<AWaterActor> It(GetWorld()); It; ++It)
    {
        FOceanSeaState Spectrum = It->SeaState;
        Spectrum.Hs = State.HsMeters;
        Spectrum.Tp = State.TpSeconds;
        Spectrum.FromDegrees = State.FromDegrees;
        if (It->SetSeaState(Spectrum))
        {
            AppliedWater=*It;
        }
        break;
    }
}
