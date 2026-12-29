#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherZone.generated.h"

UCLASS(Blueprintable)
class DYNAMICWEATHER_API AWeatherZone : public AActor
{
    GENERATED_BODY()
public:
    AWeatherZone();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fog")
    TObjectPtr<class ULocalFogVolumeComponent> Volume;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Zone",meta=(ClampMin="1"))
    float RadiusM=120.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Zone")
    bool bBlockPrecipitation=false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Zone")
    FVector WindOffsetMPS=FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Zone")
    float TemperatureOffsetC=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fog",meta=(ClampMin="0"))
    float VisibilityM=0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Fog",meta=(ClampMin="0",ClampMax="1"))
    float HeightFraction=.55f;
    UFUNCTION(BlueprintCallable, Category="Zone")
    void RefreshZone();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
};
