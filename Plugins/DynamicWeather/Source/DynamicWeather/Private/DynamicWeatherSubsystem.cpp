#include "DynamicWeatherSubsystem.h"

void UDynamicWeatherSubsystem::Register(ADynamicWeatherActor* Actor)
{
    if (Actor && Actor->GetWorld()==GetWorld()) Active = Actor;
}

void UDynamicWeatherSubsystem::Unregister(ADynamicWeatherActor* Actor)
{
    if (Active.Get()==Actor) Active.Reset();
}

bool UDynamicWeatherSubsystem::GetWeatherAtLocation(FVector Position,FWeatherState& Out) const
{
    if (!Active.IsValid()) return false;
    Out = Active->GetWeatherAtLocation(Position);
    return true;
}

bool UDynamicWeatherSubsystem::GetWeatherState(FWeatherState& Out) const
{
    if (!Active.IsValid()) return false;
    Out = Active->GetWeatherState();
    return true;
}

bool UDynamicWeatherSubsystem::SubmitWeather(FWeatherState State,EWeatherSource Origin,float Duration)
{
    if (!Active.IsValid()) return false;
    Active->SetWeatherState(State,Duration);
    Active->Source = Origin;
    return true;
}
