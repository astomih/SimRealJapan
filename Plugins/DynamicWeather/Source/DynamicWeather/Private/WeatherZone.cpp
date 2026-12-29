#include "WeatherZone.h"
#include "Components/LocalFogVolumeComponent.h"
#include "DynamicWeatherSubsystem.h"
#include "Engine/World.h"

AWeatherZone::AWeatherZone()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Center")));
    Volume=CreateDefaultSubobject<ULocalFogVolumeComponent>(TEXT("LocalFog"));
    Volume->SetupAttachment(GetRootComponent());
    Volume->SetMobility(EComponentMobility::Movable);
}

void AWeatherZone::RefreshZone()
{
    Volume->SetRelativeScale3D(FVector(FMath::Max(1.f,RadiusM)*DW::CmPerM/ULocalFogVolumeComponent::GetBaseVolumeSize()));
    Volume->SetVisibility(VisibilityM>0);
    const float Density=FMath::Clamp(3.912f*RadiusM/FMath::Max(1.f,VisibilityM),0.f,8.f);
    Volume->SetRadialFogExtinction(Density*(1-HeightFraction));
    Volume->SetHeightFogExtinction(Density*HeightFraction);
}

void AWeatherZone::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    RefreshZone();
}

void AWeatherZone::BeginPlay()
{
    Super::BeginPlay();
    RefreshZone();
    if (auto* Sub=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()) Sub->Zones.AddUnique(this);
}

void AWeatherZone::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Sub=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()) Sub->Zones.Remove(this);
    Super::EndPlay(Reason);
}

FDWZoneSample UDynamicWeatherSubsystem::SampleZones(FVector P) const
{
    FDWZoneSample Result;
    for (const auto& Ref:Zones)
    {
        const auto* Z=Ref.Get();
        if (!Z) continue;
        const double Radius=Z->RadiusM*DW::CmPerM*Z->GetActorScale3D().GetAbsMax();
        const double Distance=FVector::Distance(P,Z->GetActorLocation());
        if (Distance>=Radius) continue;
        const float Weight=1.-FMath::SmoothStep(.35,1.,Distance/Radius);
        Result.Wind+=Weight*Z->WindOffsetMPS;
        Result.Temperature+=Weight*Z->TemperatureOffsetC;
        if (Z->VisibilityM>0) Result.Extinction+=Weight/Z->VisibilityM;
        Result.bSheltered|=Z->bBlockPrecipitation;
    }
    return Result;
}
