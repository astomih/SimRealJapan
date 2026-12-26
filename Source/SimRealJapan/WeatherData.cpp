#include "WeatherData.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"

namespace WeatherData
{
FObject ParseObject(const FString& Body)
{
    FObject Result;
    if (!Body.IsEmpty()) FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Result);
    return Result;
}

double DistanceKm(FVector2D A, FVector2D B)
{
    const double LatA = FMath::DegreesToRadians(A.Y);
    const double LatB = FMath::DegreesToRadians(B.Y);
    const double H = FMath::Square(FMath::Sin((LatA - LatB) * 0.5))
        + FMath::Cos(LatA) * FMath::Cos(LatB) * FMath::Square(FMath::Sin(FMath::DegreesToRadians(A.X - B.X) * 0.5));
    return 12742.0 * FMath::Asin(FMath::Sqrt(FMath::Clamp(H, 0., 1.)));
}

bool IsRecent(FDateTime Timestamp)
{
    const double AgeMinutes = (FDateTime::UtcNow() - Timestamp).GetTotalMinutes();
    return AgeMinutes >= -15 && AgeMinutes <= 90;
}

static bool Read(const FObject& Obj, const TCHAR* Key, double Min, double Max, double& Value)
{
    return Obj && Obj->HasTypedField<EJson::Number>(Key) && Obj->TryGetNumberField(Key, Value)
        && Value >= Min && Value <= Max;
}

static FObject Current(const FObject& Root, FDateTime& Timestamp)
{
    const FObject* Data = nullptr;
    double Time;
    if (!Root || !Root->TryGetObjectField(TEXT("current"), Data)
        || !Read(*Data, TEXT("time"), 0, 4102444800., Time)) return nullptr;
    Timestamp = FDateTime::FromUnixTimestamp(static_cast<int64>(Time));
    return IsRecent(Timestamp) ? *Data : nullptr;
}

FLocalWeather ParseForecast(const FString& Body)
{
    FLocalWeather Out;
    const FObject Data = Current(ParseObject(Body), Out.ModelUTC);
    double Temp, Wind, Bearing, Rain, Interval, Cover, Code, Day;
    if (Read(Data, TEXT("temperature_2m"), -100, 70, Temp)
        && Read(Data, TEXT("wind_speed_10m"), 0, 150, Wind)
        && Read(Data, TEXT("wind_direction_10m"), 0, 360, Bearing)
        && Read(Data, TEXT("precipitation"), 0, 500, Rain)
        && Read(Data, TEXT("interval"), 60, 3600, Interval)
        && Read(Data, TEXT("cloud_cover"), 0, 100, Cover)
        && Read(Data, TEXT("weather_code"), 0, 99, Code)
        && Read(Data, TEXT("is_day"), 0, 1, Day))
    {
        Out.bValid = true;
        Out.TemperatureC = Temp;
        Out.WindSpeedMS = Wind;
        Out.WindFromDegrees = Bearing;
        Out.PrecipitationMmPerHour = Rain * 3600 / Interval;
        Out.CloudPercent = Cover;
        Out.WeatherCode = static_cast<int32>(Code);
        Out.bIsDay = Day > 0;
    }
    return Out;
}

// JMA uses [degrees, minutes] for station locations and [measurement, quality] for reports.
static bool Pair(const FObject& Obj, const TCHAR* Key, double& A, double& B)
{
    const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
    return Obj && Obj->TryGetArrayField(Key, Values) && Values->Num() == 2
        && (*Values)[0]->Type == EJson::Number && (*Values)[1]->Type == EJson::Number
        && (*Values)[0]->TryGetNumber(A) && (*Values)[1]->TryGetNumber(B);
}

static bool Measurement(const FObject& Obj, const TCHAR* Key, double Min, double Max, double& Value)
{
    double Quality;
    return Pair(Obj, Key, Value, Quality) && Quality == 0 && Value >= Min && Value <= Max;
}

FLocalWeather NearestStation(const FObject& Table, const FObject& Map, FVector2D Origin, FDateTime Timestamp)
{
    FLocalWeather Result;
    if (!Table || !Map || !IsRecent(Timestamp)) return Result;
    double BestKm = 50;
    for (const auto& Entry : Table->Values)
    {
        const FObject* Station;
        const FObject* Report;
        double Lat, LatMin, Lon, LonMin;
        if (!Entry.Value->TryGetObject(Station) || !Pair(*Station, TEXT("lat"), Lat, LatMin)
            || !Pair(*Station, TEXT("lon"), Lon, LonMin)) continue;
        const double Km = DistanceKm(Origin, FVector2D(Lon + LonMin / 60, Lat + LatMin / 60));
        if (Km > BestKm || !Map->TryGetObjectField(Entry.Key, Report)) continue;
        double Temp, Wind, Dir, Rain;
        if (!Measurement(*Report, TEXT("temp"), -90, 60, Temp)
            || !Measurement(*Report, TEXT("wind"), 0, 150, Wind)
            || !Measurement(*Report, TEXT("windDirection"), 0, 16, Dir)) continue;
        // Use a short interval to avoid showing rain for an hour after a shower ends.
        if (Measurement(*Report, TEXT("precipitation10m"), 0, 150, Rain)) Rain *= 6;
        else if (!Measurement(*Report, TEXT("precipitation1h"), 0, 500, Rain)) continue;

        BestKm = Km;
        Result.bValid = true;
        Result.ObservationUTC = Timestamp;
        FString Name;
        (*Station)->TryGetStringField(TEXT("kjName"), Name);
        Result.AmedasStation = Name + TEXT(" (") + Entry.Key + TEXT(")");
        Result.TemperatureC = Temp;
        Result.WindSpeedMS = Wind;
        Result.WindFromDegrees = FMath::Fmod(Dir * 22.5, 360.);
        Result.PrecipitationMmPerHour = Rain;
    }
    return Result;
}

FLocalWaves ParseWaves(const FString& Body, FVector2D Origin)
{
    FLocalWaves Result;
    TSharedPtr<FJsonValue> Root;
    if (Body.IsEmpty() || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Body), Root)) return Result;
    TArray<TSharedPtr<FJsonValue>> Candidates;
    if (Root->Type == EJson::Array) Candidates = Root->AsArray();
    else Candidates.Add(Root);

    double BestKm = 80;
    for (const auto& Candidate : Candidates)
    {
        const FObject* Cell;
        double Lat, Lon, Height, Peak, Bearing;
        if (!Candidate->TryGetObject(Cell) || !Read(*Cell, TEXT("latitude"), -90, 90, Lat)
            || !Read(*Cell, TEXT("longitude"), -180, 180, Lon)) continue;
        const double Km = DistanceKm(Origin, FVector2D(Lon, Lat));
        if (Km > BestKm) continue;
        FDateTime Time;
        const FObject Data = Current(*Cell, Time);
        if (!Read(Data, TEXT("wave_height"), 0, 30, Height)
            || !Read(Data, TEXT("wave_peak_period"), 1, 25, Peak)
            || !Read(Data, TEXT("wave_direction"), 0, 360, Bearing)) continue;
        BestKm = Km;
        Result.bValid = true;
        Result.ModelUTC = Time;
        Result.Latitude = Lat;
        Result.Longitude = Lon;
        Result.HsMeters = Height;
        Result.TpSeconds = Peak;
        Result.FromDegrees = Bearing;
    }
    return Result;
}
}
