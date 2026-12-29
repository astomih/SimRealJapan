#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WeatherModel.h"
#include "WeatherFeed.generated.h"

UENUM(BlueprintType)
enum class EWeatherInput : uint8 { Fixed, Preset, Procedural, JsonFile, Http, Simulator };

UCLASS(Blueprintable)
class DYNAMICWEATHER_API AWeatherFeed : public AActor, public IWeatherProvider
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    EWeatherInput Input = EWeatherInput::Fixed;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    FWeatherState Baseline;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    TObjectPtr<UWeatherPreset> Preset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    int32 Seed = 42;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    FString FileOrURL;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    EWeatherSource Origin = EWeatherSource::Observation;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Input")
    FString LastError;
    UFUNCTION(BlueprintCallable, Category="Input")
    void SubmitWeather(FWeatherState Value);
    UFUNCTION(BlueprintCallable, Category="Input")
    bool SubmitJson(const FString& Json);
    virtual bool SampleWeather_Implementation(FDateTime UTC,FWeatherLocation Location,FWeatherState& State,EWeatherSource& Source) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    TSharedPtr<class IHttpRequest,ESPMode::ThreadSafe> Request;
    FWeatherState Latest;
    bool bPending = false;
    void Fetch(FWeatherLocation Location);
};
