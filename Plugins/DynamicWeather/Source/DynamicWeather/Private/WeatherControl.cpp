#include "DynamicWeatherActor.h"
#include "DynamicWeatherSubsystem.h"
#include "Engine/World.h"

namespace
{
FDWZoneSample LocalZone(UWorld* World,FVector P)
{
    auto* Sub=World->GetSubsystem<UDynamicWeatherSubsystem>();
    return Sub ? Sub->SampleZones(P) : FDWZoneSample{};
}
}

void ADynamicWeatherActor::SetWeatherPreset(UWeatherPreset* Preset,float Duration)
{
    if (!Preset) return;
    Source = EWeatherSource::Preset;
    FWeatherTransition Settings = Preset->Transition;
    if (Duration>=0) Settings.Seconds = Duration;
    StartTransition(Preset->State,Settings);
}

void ADynamicWeatherActor::SetWeatherState(FWeatherState NewState,float Duration)
{
    Source = EWeatherSource::Fixed;
    FWeatherTransition Settings;
    Settings.Seconds = Duration;
    StartTransition(NewState,Settings);
}

void ADynamicWeatherActor::StartTransition(FWeatherState Value,const FWeatherTransition& Settings)
{
    Value.Normalize();
    Cloud->BeginTypeBlend();
    From = Current;
    To = Value;
    Blend = Settings;
    Progress = 0;
    bTransition = Blend.Seconds>0;
    if (bTransition) OnWeatherTransitionStarted.Broadcast(Value);
    else
    {
        Current = To;
        Cloud->BlendType(To.CloudType,1.f);
        RefreshWeather();
        Notify(From);
    }
}

void ADynamicWeatherActor::Notify(const FWeatherState& Previous)
{
    if (Previous.RainRateMMPerHour<=0 && Current.RainRateMMPerHour>0) OnRainStarted.Broadcast(Current.RainRateMMPerHour);
    if (Previous.RainRateMMPerHour>0 && Current.RainRateMMPerHour<=0) OnRainStopped.Broadcast(0);
    if (!Current.WindVelocityMPS.Equals(Previous.WindVelocityMPS)) OnWindChanged.Broadcast(Current.WindVelocityMPS);
    OnWeatherChanged.Broadcast(Current);
    if (GetWorld())
        if (auto* Sub = GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>(); Sub && Sub->GetWeatherActor()==this)
            Sub->OnWeatherChanged.Broadcast(Current);
}

void ADynamicWeatherActor::SetDateTime(FDateTime UTC)
{
    Time->Clock.DateTimeUTC = UTC;
    RefreshWeather();
    OnTimeChanged.Broadcast(UTC);
}

void ADynamicWeatherActor::SetTimeOfDay(float LocalHours)
{
    const auto Zone = FTimespan::FromHours(Time->Location.TimeZoneOffsetHours);
    SetDateTime((Time->Clock.DateTimeUTC+Zone).GetDate()+FTimespan::FromHours(FMath::Clamp(LocalHours,0.f,24.f))-Zone);
}

void ADynamicWeatherActor::SetTimeScale(float Scale) { Time->Clock.TimeScale = Scale; }
void ADynamicWeatherActor::SetLocation(FWeatherLocation NewLocation) { Time->Location = NewLocation; RefreshWeather(); }
void ADynamicWeatherActor::PauseWeather() { Time->Clock.bPaused = true; }
void ADynamicWeatherActor::ResumeWeather() { Time->Clock.bPaused = false; }

void ADynamicWeatherActor::SetRandomSeed(int32 Seed)
{
    Time->Clock.RandomSeed = Seed;
    Lightning->Reset(Seed);
    ImpactRandom.Initialize(Seed);
    Cloud->MapSeed = (Seed%8191)/8191.f;
}

void ADynamicWeatherActor::SetCloudCoverage(float Value)
{
    auto State = Current;
    State.CloudCoverage = Value;
    SetWeatherState(State);
}
void ADynamicWeatherActor::SetRainRate(float Value)
{
    auto State = Current;
    State.RainRateMMPerHour = Value;
    SetWeatherState(State);
}
void ADynamicWeatherActor::SetWindVelocity(FVector Value)
{
    auto State = Current;
    State.WindVelocityMPS = Value;
    SetWeatherState(State);
}
void ADynamicWeatherActor::SetVisibility(float Value)
{
    auto State = Current;
    State.VisibilityM = Value;
    SetWeatherState(State);
}
void ADynamicWeatherActor::SetTemperature(float Value)
{
    auto State = Current;
    State.TemperatureC = Value;
    SetWeatherState(State);
}

FVector ADynamicWeatherActor::LocalMeters(FVector Point) const
{
    if (Coordinates.GetObject()) return IWeatherCoordinates::Execute_ToWeatherMeters(Coordinates.GetObject(),Point);
    return DW::Meters(Point-GetActorLocation());
}
FWeatherState ADynamicWeatherActor::GetWeatherState() const { return Current; }

FVector ADynamicWeatherActor::GetWindVelocityAtLocation(FVector Point) const
{
    return Wind->Sample(Current,LocalMeters(Point),Elapsed,Time->Clock.RandomSeed)+LocalZone(GetWorld(),Point).Wind;
}

float ADynamicWeatherActor::GetTemperatureAtLocation(FVector Point) const
{
    return Current.TemperatureC - .0065*LocalMeters(Point).Z+LocalZone(GetWorld(),Point).Temperature;
}

float ADynamicWeatherActor::GetCloudDensityAtLocation(FVector Point) const
{
    return Cloud->Density(Current,LocalMeters(Point));
}

bool ADynamicWeatherActor::IsInsideCloud(FVector Point) const { return GetCloudDensityAtLocation(Point)>.04f; }
bool ADynamicWeatherActor::IsLocationSheltered(FVector Point) const { return LocalZone(GetWorld(),Point).bSheltered || Precipitation->Sheltered(Point); }

float ADynamicWeatherActor::GetPrecipitationAtLocation(FVector Point) const
{
    const FVector Local = LocalMeters(Point);
    if (Local.Z>Current.CloudBaseHeightM+Current.CloudThicknessM || IsLocationSheltered(Point)) return 0.f;
    return Cloud->RainMask(Local)*(Current.RainRateMMPerHour+Current.SnowRateMMPerHour);
}

FWeatherState ADynamicWeatherActor::GetWeatherAtLocation(FVector Point) const
{
    auto S = Current;
    S.VisibilityM=1.f/(1.f/S.VisibilityM+LocalZone(GetWorld(),Point).Extinction);
    S.WindVelocityMPS = GetWindVelocityAtLocation(Point);
    S.TemperatureC = GetTemperatureAtLocation(Point);
    S.CloudDensity = GetCloudDensityAtLocation(Point);
    S.AtmosphericPressureHPa *= FMath::Exp(-LocalMeters(Point).Z/8434.);
    const float Weight = GetPrecipitationAtLocation(Point)/FMath::Max(.00001f,S.RainRateMMPerHour+S.SnowRateMMPerHour);
    S.RainRateMMPerHour *= Weight;
    S.SnowRateMMPerHour *= Weight;
    return S;
}
