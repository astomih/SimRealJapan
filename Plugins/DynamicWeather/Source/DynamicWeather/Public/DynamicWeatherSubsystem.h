#pragma once
#include "Subsystems/WorldSubsystem.h"
#include "DynamicWeatherActor.h"
#include "DynamicWeatherSubsystem.generated.h"

struct FDWZoneSample
{
    FVector Wind=FVector::ZeroVector;
    float Temperature=0;
    float Extinction=0;
    bool bSheltered=false;
};

UCLASS()
class DYNAMICWEATHER_API UDynamicWeatherSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    TArray<TWeakObjectPtr<class AWeatherZone>> Zones;
    FDWZoneSample SampleZones(FVector P) const;
    void Register(ADynamicWeatherActor* Actor);
    void Unregister(ADynamicWeatherActor* Actor);
    UPROPERTY(BlueprintAssignable,Category="Weather") FDWWeatherChanged OnWeatherChanged;
    UFUNCTION(BlueprintPure,Category="Weather")
    ADynamicWeatherActor* GetWeatherActor() const { return Active.Get(); }
    UFUNCTION(BlueprintCallable,Category="Weather")
    bool GetWeatherAtLocation(FVector Position,FWeatherState& Out) const;
    UFUNCTION(BlueprintCallable,Category="Weather")
    bool GetWeatherState(FWeatherState& Out) const;
    UFUNCTION(BlueprintCallable,Category="Weather")
    bool SubmitWeather(FWeatherState State,EWeatherSource Origin,float Duration);
private:
    TWeakObjectPtr<ADynamicWeatherActor> Active;
};
