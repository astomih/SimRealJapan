#include "LiveWeatherSubsystem.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
constexpr double HalfExtentCm = 650;

// Cesium local axes are east, south, up. Meteorological bearings point upwind.
FVector WindVelocity(const FLocalWeather& Data)
{
    const double Angle = FMath::DegreesToRadians(Data.WindFromDegrees);
    return FVector(-FMath::Sin(Angle), FMath::Cos(Angle), 0) * Data.WindSpeedMS;
}

template<class T>
T* MakeEffect(UWorld* World)
{
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    AActor* Actor = World->SpawnActor<AActor>(Params);
    if (!Actor) return nullptr;
    T* Component = NewObject<T>(Actor);
    Actor->SetRootComponent(Component);
    Component->SetMobility(EComponentMobility::Movable);
    Component->RegisterComponent();
    return Component;
}
}

void ULiveWeatherSubsystem::ApplySky()
{
    const float Cover = Weather.CloudPercent * 0.01f;
    const float Wet = FMath::Clamp(Weather.PrecipitationMmPerHour / 10.f, 0.f, 1.f);
    const bool bMist = Weather.WeatherCode == 45 || Weather.WeatherCode == 48;
    const float SunFactor = Weather.bIsDay ? 1.f - 0.8f * Cover : 0.025f;
    const float SkyFactor = Weather.bIsDay ? 1.f - 0.35f * Cover : 0.18f;
    for (TActorIterator<ADirectionalLight> It(GetWorld()); It; ++It)
    {
        auto* Sun = It->FindComponentByClass<UDirectionalLightComponent>();
        if (!Sun || !Sun->bAtmosphereSunLight || Sun->Mobility != EComponentMobility::Movable) continue;
        if (SunIntensity < 0) SunIntensity = Sun->Intensity;
        Sun->SetIntensity(SunIntensity * SunFactor);
        break;
    }
    for (TActorIterator<ASkyLight> It(GetWorld()); It; ++It)
    {
        USkyLightComponent* Sky = It->GetLightComponent();
        if (!Sky || Sky->Mobility != EComponentMobility::Movable) continue;
        if (SkyIntensity < 0) SkyIntensity = Sky->Intensity;
        Sky->SetIntensity(SkyIntensity * SkyFactor);
        break;
    }
    // Eye adaptation can otherwise make the dimmed moonlit scene look like midday.
    if (!Night && !Weather.bIsDay)
    {
        Night = MakeEffect<UPostProcessComponent>(GetWorld());
        if (Night)
        {
            Night->bUnbound = true;
            Night->Settings.bOverride_SceneColorTint = true;
            Night->Settings.SceneColorTint = FLinearColor(0.24f, 0.42f, 0.78f);
            Night->Settings.bOverride_AutoExposureBias = true;
            Night->Settings.AutoExposureBias = -1.25f;
        }
    }
    if (Night) Night->bEnabled = Weather.bValid && !Weather.bIsDay;
    if (!Weather.bValid)
    {
        if (Fog) Fog->SetVisibility(false);
        if (Clouds) Clouds->SetVisibility(false);
        if (Drops) Drops->ClearInstances();
        Particles.Reset();
        return;
    }

    if (!Fog) Fog = MakeEffect<UExponentialHeightFogComponent>(GetWorld());
    if (Fog)
    {
        Fog->SetVisibility(true);
        Fog->SetFogDensity(bMist ? 0.16f : 0.001f + Cover * 0.006f + Wet * 0.04f);
        Fog->SetFogHeightFalloff(0.14f);
        Fog->SetFogMaxOpacity(bMist ? 0.99f : 0.82f);
    }
    if (!Clouds)
    {
        Clouds = MakeEffect<UVolumetricCloudComponent>(GetWorld());
        if (Clouds && Clouds->GetMaterial())
        {
            CloudMaterial = UMaterialInstanceDynamic::Create(Clouds->GetMaterial(), Clouds);
            Clouds->SetMaterial(CloudMaterial);
        }
    }
    if (Clouds)
    {
        Clouds->SetVisibility(Cover > 0.01f);
        Clouds->SetLayerBottomAltitude(2.5f - Wet * 1.5f);
        Clouds->SetLayerHeight(2.f + Cover * 4.f);
    }
    if (CloudMaterial)
    {
        const FVector Wind = WindVelocity(Weather);
        CloudMaterial->SetScalarParameterValue(TEXT("Cloud_GlobalCoverage"), (Cover - 0.5f) * 1.4f);
        CloudMaterial->SetVectorParameterValue(TEXT("CloudWind"), FLinearColor(Wind.X, Wind.Y, 0, 0));
    }

    if (Drops) Drops->ClearInstances();
    Particles.Reset();
    if (Weather.PrecipitationMmPerHour <= 0 || !DropMesh) return;
    if (!Drops)
    {
        Drops = MakeEffect<UInstancedStaticMeshComponent>(GetWorld());
        if (!Drops) return;
        Drops->SetCanEverAffectNavigation(false);
        Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Drops->SetCastShadow(false);
        Drops->SetStaticMesh(DropMesh);
        DropInstance = Drops->CreateDynamicMaterialInstance(0, DropMaterial);
    }
    const int32 Code = Weather.WeatherCode;
    const bool bSnow = Weather.TemperatureC <= 1 || (Code >= 71 && Code <= 77) || Code == 85 || Code == 86;
    if (DropInstance)
    {
        DropInstance->SetScalarParameterValue(TEXT("Brightness"), Weather.bIsDay ? 2.f : 0.08f);
        DropInstance->SetScalarParameterValue(TEXT("Opacity"), bSnow ? 0.85f : 0.42f);
    }
    const int32 Count = FMath::Clamp(FMath::RoundToInt(300 * FMath::Sqrt(Weather.PrecipitationMmPerHour)), 80, 1800);
    const FVector Scale = bSnow ? FVector(0.025) : FVector(0.009, 0.009, 0.20);
    PrecipitationVelocity = (WindVelocity(Weather) - FVector(0, 0, bSnow ? 1.3 : 8.)) * 100;
    const FQuat Rotation = FQuat::FindBetweenNormals(FVector::UpVector, PrecipitationVelocity.GetSafeNormal());
    FRandomStream Random(8917);
    for (int32 I = 0; I < Count; ++I)
    {
        const FVector Offset(Random.FRandRange(-HalfExtentCm, HalfExtentCm), Random.FRandRange(-HalfExtentCm, HalfExtentCm),
            Random.FRandRange(-HalfExtentCm, HalfExtentCm));
        Particles.Emplace(Rotation, Offset, Scale);
    }
    Drops->AddInstances(Particles, false, false, false);
}

void ULiveWeatherSubsystem::TickPrecipitation(float DeltaTime)
{
    if (!Drops || Particles.IsEmpty()) return;
    const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
    if (!Camera) return;
    const FVector Center = Camera->GetCameraLocation();
    // Keep particles in world space when the camera moves, recycling them across the opposite face.
    const FVector Shift = PrecipitationVelocity * DeltaTime + (Drops->GetComponentLocation() - Center);
    Drops->SetWorldLocation(Center);
    for (FTransform& Particle : Particles)
    {
        FVector P = Particle.GetLocation() + Shift;
        for (int32 Axis = 0; Axis < 3; ++Axis)
            P[Axis] -= 2 * HalfExtentCm * FMath::FloorToDouble((P[Axis] + HalfExtentCm) / (2 * HalfExtentCm));
        Particle.SetLocation(P);
    }
    Drops->BatchUpdateInstancesTransforms(0, Particles, false, true, true);
}
