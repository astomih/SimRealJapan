#pragma once

#include "LiveWeatherSubsystem.h"

namespace WeatherData
{
    using FObject = TSharedPtr<FJsonObject>;
    FObject ParseObject(const FString& Body);
    double DistanceKm(FVector2D A, FVector2D B);
    bool IsRecent(FDateTime Timestamp);
    FLocalWeather ParseForecast(const FString& Body);
    FLocalWeather NearestStation(const FObject& Table, const FObject& Map, FVector2D Origin, FDateTime Timestamp);
    FLocalWaves ParseWaves(const FString& Body, FVector2D Origin);
}
