#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RuntimeWeatherSettings.h"
#include "LiveWeatherSubsystem.generated.h"

class IHttpRequest;
class FJsonObject;
class AWaterActor;
class UMaterialInstanceDynamic;
class UInstancedStaticMeshComponent;
class UStaticMesh;

USTRUCT(BlueprintType)
struct FLocalWeather
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool bValid = false;
    UPROPERTY(BlueprintReadOnly) FString AmedasStation;
    UPROPERTY(BlueprintReadOnly) FDateTime ObservationUTC;
    UPROPERTY(BlueprintReadOnly) FDateTime ModelUTC;
    UPROPERTY(BlueprintReadOnly) float TemperatureC = 0;
    UPROPERTY(BlueprintReadOnly) float WindSpeedMS = 0;
    UPROPERTY(BlueprintReadOnly) float WindFromDegrees = 0;
    UPROPERTY(BlueprintReadOnly) float PrecipitationMmPerHour = 0;
    UPROPERTY(BlueprintReadOnly) float CloudPercent = 0;
    UPROPERTY(BlueprintReadOnly) int32 WeatherCode = -1;
    UPROPERTY(BlueprintReadOnly) bool bIsDay = true;
};

USTRUCT(BlueprintType)
struct FLocalWaves
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) bool bValid = false;
    UPROPERTY(BlueprintReadOnly) FDateTime ModelUTC;
    UPROPERTY(BlueprintReadOnly) double Latitude = 0;
    UPROPERTY(BlueprintReadOnly) double Longitude = 0;
    UPROPERTY(BlueprintReadOnly) float HsMeters = 0;
    UPROPERTY(BlueprintReadOnly) float TpSeconds = 0;
    UPROPERTY(BlueprintReadOnly) float FromDegrees = 0;
};

/** Play worlds only. The level's authored lighting and ocean remain the offline defaults. */
UCLASS(Config=Game)
class SIMREALJAPAN_API ULiveWeatherSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    ULiveWeatherSubsystem();
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual void Tick(float DeltaTime) override;
    virtual TStatId GetStatId() const override;
    virtual void Deinitialize() override;

    UPROPERTY(BlueprintReadOnly, Category="Live Weather") FLocalWeather Weather;
    UPROPERTY(BlueprintReadOnly, Category="Live Weather") FLocalWaves Waves;

    UPROPERTY(BlueprintReadOnly, Category="Live Weather") FRuntimeWeatherSettings Settings;
    UFUNCTION(BlueprintCallable, Category="Live Weather") bool ApplySettings(const FRuntimeWeatherSettings& Value);
    UFUNCTION(BlueprintCallable, Category="Live Weather") bool SaveSettings();
    UFUNCTION(BlueprintCallable, Category="Live Weather") bool LoadSettings();
    UFUNCTION(BlueprintCallable, Category="Live Weather") bool RefreshNow();
    UFUNCTION(BlueprintPure, Category="Live Weather") FString SettingsPath() const;
    UFUNCTION(BlueprintCallable, Category="Live Weather") bool ChoosePreset(int32 Index);
    FString SyncStatus() const;
    FString WaveStatus() const;
    FString FileStatus;
    bool bDirty=false;
    static FWeatherState FromReport(const FLocalWeather& Data);
    static constexpr int32 PresetCount=15;
    int32 PresetIndex=INDEX_NONE;

private:
    UPROPERTY() TArray<TObjectPtr<UWeatherPreset>> Presets;
    TWeakObjectPtr<class ADynamicWeatherActor> SkyActor;
    bool bStarted=false;
    bool bWeatherError=false;
    bool bWaveError=false;
    double NextClockSync=0;
    void StartSettings();
    void ConfigureActor(bool bClock,bool bState,bool bInstant);
    void UpdateSky(bool bInstant);
    void SetManualWaves();

    UPROPERTY(Config) bool bEnabled = true;
    UPROPERTY(Config) bool bSyncWaves = true;
    UPROPERTY(Config) int32 RefreshSeconds = 600;

    using FRequest = TSharedPtr<IHttpRequest, ESPMode::ThreadSafe>;
    TArray<FRequest> Requests;
    TSharedPtr<FJsonObject> StationTable;
    FVector2D Origin = FVector2D::ZeroVector; // longitude, latitude
    bool bHaveOrigin = false;
    double NextPoll = 0;
    double NextFetch = 0;
    double LastFetch = -1e6;
    FLocalWeather Forecast;
    FLocalWeather Observation;
    int32 PendingWeather = 0;
    TWeakObjectPtr<AWaterActor> AppliedWater;
    void MatchPreset();
    bool Commit(const FRuntimeWeatherSettings& Value,UWeatherPreset* Preset,bool bReload);

    UPROPERTY(Transient) TObjectPtr<class UExponentialHeightFogComponent> Fog;
    UPROPERTY(Transient) TObjectPtr<class UVolumetricCloudComponent> Clouds;
    UPROPERTY(Transient) TObjectPtr<class UPostProcessComponent> Night;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> CloudMaterial;
    UPROPERTY(Transient) TObjectPtr<UStaticMesh> DropMesh;
    UPROPERTY(Transient) TObjectPtr<class UMaterialInterface> DropMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DropInstance;
    UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Drops;
    TArray<FTransform> Particles;
    FVector PrecipitationVelocity = FVector::ZeroVector;
    float SunIntensity = -1;
    float SkyIntensity = -1;

    void CancelRequests();
    void Get(const FString& Url, TFunction<void(const FString&)> Callback);
    void Fetch();
    void FetchAmedas();
    void FetchWaves(bool bSearchNearby);
    void FinishWeather();
    void ApplyWaves(const FLocalWaves& State);
    void ApplySky();
    void TickPrecipitation(float DeltaTime);
};
