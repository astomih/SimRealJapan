#pragma once

#include "CoreMinimal.h"
#include "WeatherModel.h"
#include "Components/ActorComponent.h"
#include "WeatherComponents.generated.h"

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherTimeComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    FWeatherTime Clock;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Time")
    FWeatherLocation Location;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Time")
    float SunElevation = 0.f;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Time")
    float MoonIllumination = 0.f;
    FVector ToSun, ToMoon;
    double LunarAngle = 0.;
    double Sidereal = 0.;
    void Advance(double Seconds);
    void Calculate();
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherCloudComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds")
    float MapExtentM = 120000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds|Cirrus", meta=(ClampMin="0",ClampMax="1"))
    float UpperCoverage = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds|Cirrus", meta=(ClampMin="0"))
    float UpperBaseM = 8200.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds|Cirrus", meta=(ClampMin="200"))
    float UpperThicknessM = 1100.f;
    FVector UpperAdvectionM = FVector::ZeroVector;
    void BeginTypeBlend();
    void BlendType(EWeatherCloudType Target,float Alpha);
    float GetTypeWeight(int Index) const { return TypeWeights[Index]; }
    float UpperBottom(const FWeatherState& State) const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds")
    float Shear = .35f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds")
    float UpdraftMPS = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds")
    float ShadowStrength = .85f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Clouds")
    float ShadowDistanceKm = 60.f;
    FVector AdvectionM = FVector::ZeroVector;
    double Evolution = 0.;
    void Advance(const FVector& Wind, double Seconds);
    float Density(const FWeatherState& State, FVector Point) const;
    float RainMask(FVector Point) const;
    void Apply(class UVolumetricCloudComponent* Volume, const FWeatherState& State, EWeatherQuality Quality);
    UPROPERTY(EditAnywhere, Category="Clouds")
    TObjectPtr<class UMaterialInterface> CloudMaterial;
    UPROPERTY(Transient)
    TObjectPtr<class UMaterialInstanceDynamic> Instance;
    UPROPERTY(EditAnywhere, Category="Clouds")
    TObjectPtr<class UWeatherFieldData> Field;
    FVector FlashPosition = FVector::ZeroVector;
    float Flash = 0.f;
    float FlashRadiusM = 1100.f;
    float MapSeed = 0.f;
private:
    float TypeWeights[8] = {1.f};
    float StartWeights[8] = {1.f};
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherWindComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind")
    float ShearPerKm = .08f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind")
    float ThermalMPS = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind")
    FVector LocalVelocityMPS = FVector::ZeroVector;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind")
    float LocalRadiusM = 500.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wind")
    FVector LocalCenterM = FVector::ZeroVector;
    FVector Sample(const FWeatherState& State, FVector Point, double Seconds, int32 Seed) const;
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherPrecipitationComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation")
    float CheckHeightM = 300.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation")
    float RadiusM = 18.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation")
    float RippleExtentM = 20.f;
    UPROPERTY(VisibleInstanceOnly, Transient, BlueprintReadOnly, Category="Precipitation")
    TObjectPtr<class UTextureRenderTarget2D> RippleHeight;
    UPROPERTY(VisibleInstanceOnly, Transient, BlueprintReadOnly, Category="Precipitation")
    FVector RippleCenter = FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<class UTextureRenderTarget2D> RippleSpare;
    float WaveTimeLeft = 0.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation|Shelter")
    bool bCaptureShelter = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Precipitation|Shelter", meta=(ClampMin="0.1"))
    float ShelterRefreshSeconds = 1.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Precipitation|Shelter")
    TObjectPtr<class UTextureRenderTarget2D> RoofDepth;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Precipitation|Shelter")
    FVector RoofOrigin = FVector::ZeroVector;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Precipitation|Shelter")
    float RoofSpanCm = 0.f;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Precipitation|Shelter")
    int32 CaptureCount = 0;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> RainMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SnowMaterial;
    UFUNCTION(BlueprintCallable, Category="Precipitation|Shelter")
    void BindShelterMaterial(UMaterialInstanceDynamic* Material);
    void DiscoverSurfaces();
    void RefreshShelter(FVector Eye,double Radius,EWeatherQuality Quality,float Delta,bool Active);
    bool Sheltered(FVector WorldPosition) const;
    float LensWater = 0.f;
    FVector LastCamera = FVector::ZeroVector;
    double DropBudget = 0.;
private:
    UPROPERTY(Transient) TObjectPtr<class USceneCaptureComponent2D> Capture;
    TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> Bound;
    float Age=0.f;
    void ApplyGrid(UMaterialInstanceDynamic* MID) const;
    void UpdateBindings();
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherEnvironmentComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    FWeatherAccumulation Accumulation;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float FogExtinctionScale = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float FogDistribution = .65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float FogRangeM = 5000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float Rayleigh = .0331f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float Mie = .003996f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Environment")
    float Absorption = 1.f;
    void ApplyFog(class UExponentialHeightFogComponent* Fog, const FWeatherState& State, EWeatherQuality Quality);
    static float FogDensity(float VisibilityM);
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherLightningComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lightning")
    float DistanceM = 3000.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lightning")
    float RadiusM = 1100.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lightning")
    float SoundSpeedMPS = 343.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lightning")
    bool bUseRibbons = true;
    UPROPERTY(Transient) TObjectPtr<class UNiagaraSystem> RibbonSystem;
    UPROPERTY(Transient) TArray<TObjectPtr<class UNiagaraComponent>> Strands;
    TArray<FVector> Path;
    TArray<FVector> Branch;
    FRandomStream Random;
    float Hazard = 0.f, Threshold = 1.f;
    float Age = 10.f;
    FVector Strike = FVector::ZeroVector;
    bool Advance(double Seconds,float Rate);
    void Reset(int32 Seed);
    float Intensity() const;
};

UCLASS(ClassGroup=Weather, BlueprintType)
class DYNAMICWEATHER_API UWeatherAudioComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
    float RainGain = .75f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
    float WindGain = .4f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
    float ThunderGain = 1.f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio")
    float IndoorsGain = .17f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Audio",meta=(ClampMin="0",ClampMax="1"))
    float Hail = 0.f;
    UPROPERTY(Transient) TArray<TObjectPtr<class UAudioComponent>> Voices;
    TArray<float> Pending;
    float MixIn = 0.f;
    void Initialize();
    void Mix(const FWeatherState& State,FVector Ear,float Delta);
    float ThunderDelay(FVector Listener,FVector Strike,float Speed) const;
    float Gain(float Rate, float Ref, bool Indoor) const;
};

UCLASS()
class DYNAMICWEATHER_API UWeatherFieldData : public UDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY() TArray<FColor> Map;
    UPROPERTY() TArray<FColor> BaseNoise;
    UPROPERTY() TArray<FColor> DetailNoise;
    UPROPERTY() TArray<FColor> Profiles;
    UPROPERTY() TArray<FColor> Curl;
};
