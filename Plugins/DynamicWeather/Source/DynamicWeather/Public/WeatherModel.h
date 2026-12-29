#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Curves/CurveFloat.h"
#include "UObject/Interface.h"
#include "WeatherModel.generated.h"

UENUM(BlueprintType)
enum class EWeatherCloudType : uint8 { Cumulus, Cumulonimbus, Stratus, Stratocumulus, Nimbostratus, Altocumulus, Altostratus, Cirrus };

UENUM(BlueprintType)
enum class EWeatherQuality : uint8 { Low, Medium, High, Epic, Cinematic };

UENUM(BlueprintType)
enum class EWeatherSource : uint8 { Fixed, Preset, Procedural, Observation, Forecast, Interpolated, Simulator };

USTRUCT(BlueprintType)
struct DYNAMICWEATHER_API FWeatherState
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    EWeatherCloudType CloudType = EWeatherCloudType::Cumulus;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    FVector WindVelocityMPS = FVector(5.,1.,0.);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float CloudCoverage = .52f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float CloudDensity = .8f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float CloudBaseHeightM = 1400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float CloudThicknessM = 2400.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float CloudErosion = .3f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float RainRateMMPerHour = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float SnowRateMMPerHour = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float TemperatureC = 20.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float RelativeHumidity = .55f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float AtmosphericPressureHPa = 1013.25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float VisibilityM = 40000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float GustStrengthMPS = 2.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float Turbulence = .2f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float LightningRatePerMinute = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="State")
    float AerosolDensity = .1f;
    void Normalize();
    static float DensityWeight(float Alpha,const struct FWeatherTransition* Transition);
    static FWeatherState Blend(const FWeatherState& A, const FWeatherState& B, float Alpha,
        const struct FWeatherTransition* Transition = nullptr);
};
USTRUCT(BlueprintType)
struct DYNAMICWEATHER_API FWeatherAccumulation
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Accumulation")
    float Wetness = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Accumulation")
    float PuddleAmount = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Accumulation")
    float SnowDepthM = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Accumulation")
    float IceAmount = 0.f;
    void Integrate(const FWeatherState& State, double Seconds);
};
USTRUCT(BlueprintType)
struct DYNAMICWEATHER_API FWeatherLocation
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Location")
    double Latitude = 35.68;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Location")
    double Longitude = 139.76;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Location")
    double AltitudeM = 0.;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Location")
    float TimeZoneOffsetHours = 9.f;

};
USTRUCT(BlueprintType)
struct DYNAMICWEATHER_API FWeatherTime
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    FDateTime DateTimeUTC = FDateTime(2026,6,21,5,0);
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    float TimeScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    int32 RandomSeed = 42;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    bool bPaused = false;

};
USTRUCT(BlueprintType)
struct DYNAMICWEATHER_API FWeatherTransition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    float Seconds = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Coverage = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Density = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Wind = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Rain = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Snow = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Fog = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Lightning = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Transition")
    TObjectPtr<UCurveFloat> Temperature = nullptr;

};

UCLASS(BlueprintType)
class DYNAMICWEATHER_API UWeatherPreset : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preset")
    FWeatherState State;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Preset")
    FWeatherTransition Transition;
};

UINTERFACE(BlueprintType, Blueprintable)
class DYNAMICWEATHER_API UWeatherProvider : public UInterface
{
    GENERATED_BODY()
};

class DYNAMICWEATHER_API IWeatherProvider
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Weather")
    bool SampleWeather(FDateTime UTC, FWeatherLocation Location, FWeatherState& State, EWeatherSource& Source);
};

UINTERFACE(BlueprintType, Blueprintable)
class DYNAMICWEATHER_API UWeatherCoordinates : public UInterface
{
    GENERATED_BODY()
};

class DYNAMICWEATHER_API IWeatherCoordinates
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Weather")
    FVector ToWeatherMeters(FVector WorldPosition);
};

namespace DW
{
    constexpr double CmPerM = 100.;
    constexpr double MPerKm = 1000.;
    constexpr double SecondsPerHour = 3600.;
    constexpr double PlanetRadiusM = 6360000.;
    inline FVector Meters(const FVector& WorldPosition) { return WorldPosition / CmPerM; }
}
