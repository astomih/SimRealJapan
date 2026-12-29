#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/BlendableInterface.h"
#include "WeatherComponents.h"
#include "DynamicWeatherActor.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWWeatherChanged, FWeatherState, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWWeatherTransitionStarted, FWeatherState, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWWeatherTransitionCompleted, FWeatherState, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWSunrise, FDateTime, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWSunset, FDateTime, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWRainStarted, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWRainStopped, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWLightningStrike, FVector, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWWindChanged, FVector, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDWTimeChanged, FDateTime, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDWRainImpact, FVector, Position, float, Intensity);

UENUM(BlueprintType)
enum class EWeatherOverlay : uint8 { None, WeatherMap, Shelter };

UCLASS(Blueprintable)
class DYNAMICWEATHER_API ADynamicWeatherActor : public AActor, public IBlendableInterface
{
    GENERATED_BODY()
public:
    ADynamicWeatherActor();
    virtual void OverrideBlendableSettings(FSceneView& View,float Weight) const override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void Tick(float DeltaSeconds) override;
    virtual bool ShouldTickIfViewportsOnly() const override { return bPreview; }
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Root")
    TObjectPtr<class USceneComponent> Root;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Atmosphere")
    TObjectPtr<class USkyAtmosphereComponent> Atmosphere;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Volume")
    TObjectPtr<class UVolumetricCloudComponent> Volume;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sun")
    TObjectPtr<class UDirectionalLightComponent> Sun;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Moon")
    TObjectPtr<class UDirectionalLightComponent> Moon;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Sky")
    TObjectPtr<class USkyLightComponent> Sky;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Fog")
    TObjectPtr<class UExponentialHeightFogComponent> Fog;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Post")
    TObjectPtr<class UPostProcessComponent> Post;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Time")
    TObjectPtr<class UWeatherTimeComponent> Time;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Cloud")
    TObjectPtr<class UWeatherCloudComponent> Cloud;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Wind")
    TObjectPtr<class UWeatherWindComponent> Wind;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Precipitation")
    TObjectPtr<class UWeatherPrecipitationComponent> Precipitation;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Environment")
    TObjectPtr<class UWeatherEnvironmentComponent> Environment;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Lightning")
    TObjectPtr<class UWeatherLightningComponent> Lightning;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Audio")
    TObjectPtr<class UWeatherAudioComponent> Audio;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="General")
    FWeatherState InitialState;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="General")
    TObjectPtr<UWeatherPreset> InitialPreset;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="General")
    bool bPreview = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="General")
    bool bDebug = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Debug")
    EWeatherOverlay Overlay = EWeatherOverlay::None;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Performance")
    EWeatherQuality Quality = EWeatherQuality::High;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Performance")
    float UpdateHz = 30.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Performance")
    bool bRealTimeCapture = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Existing")
    TObjectPtr<AActor> ExistingSun;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Existing")
    TObjectPtr<AActor> ExistingSky;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Existing")
    TObjectPtr<AActor> ExistingAtmosphere;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Existing")
    TObjectPtr<AActor> ExistingFog;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Atmosphere")
    float SunLux = 85000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Atmosphere")
    float MoonLux = .25f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Atmosphere")
    float SkyIntensity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Atmosphere")
    float StarIntensity = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation")
    bool bLensDrops = true;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> Optics;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    TScriptInterface<IWeatherProvider> Provider;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    TScriptInterface<IWeatherCoordinates> Coordinates;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Input")
    float PollSeconds = 60.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Input")
    EWeatherSource Source = EWeatherSource::Fixed;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWWeatherChanged OnWeatherChanged;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWWeatherTransitionStarted OnWeatherTransitionStarted;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWWeatherTransitionCompleted OnWeatherTransitionCompleted;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWSunrise OnSunrise;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWSunset OnSunset;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWRainStarted OnRainStarted;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWRainStopped OnRainStopped;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWLightningStrike OnLightningStrike;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWWindChanged OnWindChanged;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWTimeChanged OnTimeChanged;
    UPROPERTY(BlueprintAssignable, Category="Events") FDWRainImpact OnRainImpact;

    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetWeatherPreset(UWeatherPreset* Preset, float Duration = -1.f);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetWeatherState(FWeatherState NewState, float Duration = 0.f);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetTimeOfDay(float LocalHours);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetDateTime(FDateTime UTC);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetTimeScale(float Scale);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetLocation(FWeatherLocation NewLocation);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetCloudCoverage(float Coverage);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetRainRate(float MMPerHour);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetWindVelocity(FVector VelocityMPS);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetVisibility(float Meters);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetTemperature(float Celsius);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void TriggerLightning(FVector WorldPosition);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void PauseWeather();
    UFUNCTION(BlueprintCallable, Category="Weather")
    void ResumeWeather();
    UFUNCTION(BlueprintCallable, Category="Weather")
    void SetRandomSeed(int32 Seed);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void AdvanceWeather(float Seconds);
    UFUNCTION(BlueprintCallable, Category="Weather")
    void RefreshWeather();
    UFUNCTION(BlueprintPure, Category="Weather")
    FWeatherState GetWeatherState() const;
    UFUNCTION(BlueprintPure, Category="Weather")
    FWeatherState GetWeatherAtLocation(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    FVector GetWindVelocityAtLocation(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    float GetCloudDensityAtLocation(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    float GetPrecipitationAtLocation(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    float GetTemperatureAtLocation(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    bool IsInsideCloud(FVector WorldPosition) const;
    UFUNCTION(BlueprintPure, Category="Weather")
    bool IsLocationSheltered(FVector WorldPosition) const;
    FVector LocalMeters(FVector Point) const;
    double Elapsed = 0.;
private:
    UPROPERTY() TObjectPtr<class UNiagaraComponent> RainFX;
    UPROPERTY() TObjectPtr<class UNiagaraComponent> SnowFX;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Splashes;
    UPROPERTY() TObjectPtr<class UInstancedStaticMeshComponent> Bolt;
    void InitializeWeather();
    void InitializeParticles();
    void UpdateParticles(float Delta,FVector Eye);
    void BuildBolt(FVector End);
    struct FImpact { FVector Position,Up; double Age; };
    TArray<FImpact> Impacts;
    TArray<FTransform> SplashTransforms;
    FRandomStream ImpactRandom;
    bool bHasEye = false;
    UPROPERTY(Transient) TObjectPtr<class UMaterialParameterCollection> Collection;
    void StartTransition(FWeatherState Value,const FWeatherTransition& Settings);
    void Notify(const FWeatherState& Previous);
    void Lighting();
    virtual void Destroyed() override;
    void ReleaseExisting();
    FSimpleDelegate RestoreSun, RestoreSky, RestoreAir, RestoreFog;
    void UpdateEffects(float Delta);
    UPROPERTY(Transient) FWeatherTransition Blend;
    FWeatherState Current, From, To;
    float Progress = 0.f, PollIn = 0.f, SkyIn = 0.f;
    bool bTransition = false;
};
