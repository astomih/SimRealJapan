#pragma once

#include "CoreMinimal.h"
#include "WeatherModel.h"
#include "RuntimeWeatherSettings.generated.h"

USTRUCT(BlueprintType)
struct SIMREALJAPAN_API FRuntimeWeatherSettings
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) int32 Version = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLiveWeather = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLiveWaves = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bRealClock = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 RefreshSeconds = 600;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float BlendSeconds = 8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) int32 LocalDate = 20260621;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float LocalHour = 14;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float TimeScale = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) EWeatherQuality Quality = EWeatherQuality::High;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float UpperCoverage = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bLensDrops = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bShelter = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float WaveHeightM = 1.5f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float PeakPeriodS = 6;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float WaveFromDegrees = 0;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) FWeatherState Manual;

    FDateTime Midnight() const { return FDateTime(LocalDate/10000,LocalDate/100%100,LocalDate%100); }
    void SetDay(const FDateTime& Day) { LocalDate=Day.GetYear()*10000+Day.GetMonth()*100+Day.GetDay(); }
    bool IsValid() const;
    bool Save(const FString& Path) const;
    bool Load(const FString& Path);
};
