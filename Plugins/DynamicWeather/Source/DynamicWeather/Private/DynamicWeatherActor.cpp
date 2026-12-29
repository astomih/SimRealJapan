#include "DynamicWeatherActor.h"
#include "DynamicWeatherSubsystem.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "SceneView.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "DrawDebugHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"

ADynamicWeatherActor::ADynamicWeatherActor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
#if WITH_EDITORONLY_DATA
    bIsSpatiallyLoaded = false;
#endif
    Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
    Atmosphere->SetupAttachment(Root);
    Volume = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Volume"));
    Volume->SetupAttachment(Root);
    Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(Root);
    Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
    Moon->SetupAttachment(Root);
    Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Sky->SetupAttachment(Root);
    Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
    Fog->SetupAttachment(Root);
    Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
    Post->SetupAttachment(Root);
    Time = CreateDefaultSubobject<UWeatherTimeComponent>(TEXT("Time"));
    Cloud = CreateDefaultSubobject<UWeatherCloudComponent>(TEXT("Cloud"));
    Wind = CreateDefaultSubobject<UWeatherWindComponent>(TEXT("Wind"));
    Precipitation = CreateDefaultSubobject<UWeatherPrecipitationComponent>(TEXT("Precipitation"));
    Environment = CreateDefaultSubobject<UWeatherEnvironmentComponent>(TEXT("Environment"));
    Lightning = CreateDefaultSubobject<UWeatherLightningComponent>(TEXT("Lightning"));
    Audio = CreateDefaultSubobject<UWeatherAudioComponent>(TEXT("Audio"));
    for (USceneComponent* C : TArray<USceneComponent*>{Sun,Moon,Sky,Fog,Volume,Atmosphere})
        C->SetMobility(EComponentMobility::Movable);
    RainFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Drops"));
    SnowFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Flakes"));
    for (auto* FX : {RainFX.Get(),SnowFX.Get()})
    {
        FX->SetupAttachment(Root);
        FX->SetAutoActivate(false);
    }
    Splashes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Splashes"));
    Bolt = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Bolt"));
    for (auto* Mesh : {Splashes.Get(),Bolt.Get()})
    {
        Mesh->SetupAttachment(Root);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetVisibility(false);
    }
    Post->bUnbound = true;
    Volume->SetTracingStartMaxDistance(350.f);
    Volume->SetTracingMaxDistance(160.f);
    Sky->SetRealTimeCapture(true);
    Moon->SetAtmosphereSunLightIndex(1);
    Moon->SetLightColor(FLinearColor(.63,.75,1.));
    Moon->SetAtmosphereSunDiskColorScale(FLinearColor::Black);
    Sun->SetAtmosphereSunLightIndex(0);
    Sun->SetDynamicShadowDistanceMovableLight(50000);
    Sun->SetCastVolumetricShadow(true);
}

void ADynamicWeatherActor::OverrideBlendableSettings(FSceneView& View,float Weight) const
{
    if (!Optics || !View.State || Weight<=0.f) return;
    // 通常のブレンドはスカラーとベクトルだけを複製する。遮蔽用 RT を含む MID を直接渡す。
    const FPostProcessMaterialNode Node(Optics.Get(),BL_SceneColorAfterTonemapping,0,false);
    View.FinalPostProcessSettings.BlendableManager.PushBlendableData(Weight,Node);
}

void ADynamicWeatherActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    InitializeWeather();
}

void ADynamicWeatherActor::InitializeWeather()
{
    Collection = LoadObject<UMaterialParameterCollection>(nullptr,TEXT("/DynamicWeather/Materials/MPC_DynamicWeather.MPC_DynamicWeather"));
    InitializeParticles();
    if (!Optics && GetNetMode()!=NM_DedicatedServer)
    {
        if (auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWOptics.M_DWOptics")))
        {
            Optics=UMaterialInstanceDynamic::Create(Parent,this);
            Post->Settings.WeightedBlendables.Array.RemoveAll([Parent](const FWeightedBlendable& Item)
            {
                const auto* M=Cast<UMaterialInstanceDynamic>(Item.Object);
                return M && M->Parent==Parent;
            });
            Post->AddOrUpdateBlendable(this);
        }
    }
    if (Optics) Precipitation->BindShelterMaterial(Optics);
    Current = InitialPreset ? InitialPreset->State : InitialState;
    Current.Normalize();
    bTransition=false;
    Cloud->BlendType(Current.CloudType,1.f);
    Source = InitialPreset ? EWeatherSource::Preset : EWeatherSource::Fixed;
    SetRandomSeed(Time->Clock.RandomSeed);
    SetActorTickInterval(1.f/FMath::Clamp(UpdateHz,1.f,120.f));
    RefreshWeather();
}

void ADynamicWeatherActor::BeginPlay()
{
    Super::BeginPlay();
    Audio->Initialize();
    Precipitation->DiscoverSurfaces();
    if (auto* Sub = GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()) Sub->Register(this);
    InitializeWeather();
}

void ADynamicWeatherActor::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* Sub = GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>()) Sub->Unregister(this);
    ReleaseExisting();
    Super::EndPlay(Reason);
}

void ADynamicWeatherActor::RefreshWeather()
{
    if (!Cloud->CloudMaterial)
        Cloud->CloudMaterial = LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWCloud.M_DWCloud"));
    if (!Cloud->Field)
        Cloud->Field = LoadObject<UWeatherFieldData>(nullptr,TEXT("/DynamicWeather/VolumeTextures/DA_Field.DA_Field"));
    Time->Calculate();
    Lighting();
    Cloud->Apply(Volume,Current,Quality);
}

void ADynamicWeatherActor::Destroyed()
{
    ReleaseExisting();
    Super::Destroyed();
}

void ADynamicWeatherActor::ReleaseExisting()
{
    for (auto* Restore : {&RestoreSun,&RestoreSky,&RestoreAir,&RestoreFog})
    {
        Restore->ExecuteIfBound();
        Restore->Unbind();
    }
}

namespace
{
FSimpleDelegate Snapshot(UDirectionalLightComponent* C)
{
    return FSimpleDelegate::CreateWeakLambda(C,[C,Rotation=C->GetRelativeRotation(),Lux=C->Intensity,
        Solar=bool(C->bAtmosphereSunLight),Index=C->AtmosphereSunLightIndex,Clouds=bool(C->bCastCloudShadows),
        Air=bool(C->bCastShadowsOnAtmosphere),OnClouds=bool(C->bCastShadowsOnClouds),Strength=C->CloudShadowStrength,
        Atmospheric=C->CloudShadowOnAtmosphereStrength,Extent=C->CloudShadowExtent,Resolution=C->CloudShadowMapResolutionScale,
        Occlusion=bool(C->bEnableLightShaftOcclusion),Bloom=bool(C->bEnableLightShaftBloom),Scale=C->BloomScale]()
    {
        C->SetRelativeRotation(Rotation);
        C->SetIntensity(Lux);
        C->SetAtmosphereSunLight(Solar);
        C->SetAtmosphereSunLightIndex(Index);
        C->bCastCloudShadows=Clouds;
        C->bCastShadowsOnAtmosphere=Air;
        C->bCastShadowsOnClouds=OnClouds;
        C->CloudShadowStrength=Strength;
        C->CloudShadowOnAtmosphereStrength=Atmospheric;
        C->CloudShadowExtent=Extent;
        C->CloudShadowMapResolutionScale=Resolution;
        C->SetEnableLightShaftOcclusion(Occlusion);
        C->SetEnableLightShaftBloom(Bloom);
        C->SetBloomScale(Scale);
        C->MarkRenderStateDirty();
    });
}

FSimpleDelegate Snapshot(USkyLightComponent* C)
{
    return FSimpleDelegate::CreateWeakLambda(C,[C,Realtime=C->bRealTimeCapture,Intensity=C->Intensity]()
    {
        C->SetRealTimeCapture(Realtime);
        C->SetIntensity(Intensity);
    });
}

FSimpleDelegate Snapshot(USkyAtmosphereComponent* C)
{
    return FSimpleDelegate::CreateWeakLambda(C,[C,Rayleigh=C->RayleighScatteringScale,
        Mie=C->MieScatteringScale,Absorption=C->OtherAbsorptionScale]()
    {
        C->SetRayleighScatteringScale(Rayleigh);
        C->SetMieScatteringScale(Mie);
        C->SetOtherAbsorptionScale(Absorption);
    });
}

FSimpleDelegate Snapshot(UExponentialHeightFogComponent* C)
{
    return FSimpleDelegate::CreateWeakLambda(C,[C,Density=C->FogDensity,Falloff=C->FogHeightFalloff,
        Volumetric=C->bEnableVolumetricFog,Distance=C->VolumetricFogDistance,
        Extinction=C->VolumetricFogExtinctionScale,Distribution=C->VolumetricFogScatteringDistribution]()
    {
        C->SetFogDensity(Density);
        C->SetFogHeightFalloff(Falloff);
        C->SetVolumetricFog(Volumetric);
        C->SetVolumetricFogDistance(Distance);
        C->SetVolumetricFogExtinctionScale(Extinction);
        C->SetVolumetricFogScatteringDistribution(Distribution);
    });
}

template<typename T>
T* Resolve(T* Owned,AActor* Other,FSimpleDelegate& Restore)
{
    T* External=IsValid(Other) && Other!=Owned->GetOwner() && Other->GetWorld()==Owned->GetWorld()
        ? Other->FindComponentByClass<T>() : nullptr;
    if (!IsValid(External)) External=nullptr;
    if (Restore.IsBound() && !Restore.IsBoundToObject(External))
    {
        Restore.ExecuteIfBound();
        Restore.Unbind();
    }
    if (External && !Restore.IsBound()) Restore=Snapshot(External);
    Owned->SetVisibility(!External);
    return External ? External : Owned;
}
}

void ADynamicWeatherActor::Lighting()
{
    auto* Key = Resolve(Sun.Get(),ExistingSun,RestoreSun);
    auto* Fill = Resolve(Sky.Get(),ExistingSky,RestoreSky);
    auto* Air = Resolve(Atmosphere.Get(),ExistingAtmosphere,RestoreAir);
    auto* Haze = Resolve(Fog.Get(),ExistingFog,RestoreFog);
    const float Day = FMath::SmoothStep(-5.f,3.f,Time->SunElevation);
    Key->SetWorldRotation((-Time->ToSun).Rotation());
    Key->SetAtmosphereSunLight(true);
    Key->SetAtmosphereSunLightIndex(0);
    Key->SetIntensity(Day*SunLux);
    const bool Low = Quality==EWeatherQuality::Low;
    const float Res = .25f+.375f*int(Quality);
    constexpr float ShadowRangeScale[]={0.25f,.6f,1.f,1.25f,1.5f};
    const float Extent=Cloud->ShadowDistanceKm*ShadowRangeScale[int(Quality)];
    if (Key->bCastCloudShadows==Low || !Key->bCastShadowsOnAtmosphere || !Key->bCastShadowsOnClouds ||
        Key->CloudShadowStrength!=Cloud->ShadowStrength || Key->CloudShadowExtent!=Extent ||
        Key->CloudShadowMapResolutionScale!=Res)
    {
        Key->bCastCloudShadows = !Low;
        Key->bCastShadowsOnAtmosphere = true;
        Key->bCastShadowsOnClouds = true;
        Key->CloudShadowStrength = Cloud->ShadowStrength;
        Key->CloudShadowOnAtmosphereStrength = Cloud->ShadowStrength;
        Key->CloudShadowExtent = Extent;
        Key->CloudShadowMapResolutionScale = Res;
        Key->MarkRenderStateDirty();
    }
    Key->SetEnableLightShaftOcclusion(Low);
    Key->SetEnableLightShaftBloom(Low);
    Key->SetBloomScale(Low ? .06f : 0.f);
    Moon->SetAtmosphereSunLight(true);
    Moon->SetWorldRotation((-Time->ToMoon).Rotation());
    Moon->SetIntensity(MoonLux*Time->MoonIllumination*(1.f-Day)*FMath::SmoothStep(-.03,.08,Time->ToMoon.Z));
    Fill->SetRealTimeCapture(bRealTimeCapture);
    Fill->SetIntensity(SkyIntensity);
    Air->SetRayleighScatteringScale(Environment->Rayleigh);
    Air->SetMieScatteringScale(Environment->Mie*(1.f+Current.AerosolDensity*3.f));
    Air->SetOtherAbsorptionScale(GetDefault<USkyAtmosphereComponent>()->OtherAbsorptionScale*Environment->Absorption);
    Environment->ApplyFog(Haze,Current,Quality);
}

void ADynamicWeatherActor::AdvanceWeather(float Seconds)
{
    if (Seconds<=0 || Time->Clock.bPaused) return;
    const double Sim = Seconds*Time->Clock.TimeScale;
    const auto OldUTC = Time->Clock.DateTimeUTC;
    const auto Previous = Current;
    Time->Advance(Seconds);
    Elapsed += Sim;
    if (bTransition)
    {
        Progress = FMath::Min(1.f,Progress+Seconds/Blend.Seconds);
        Current = FWeatherState::Blend(From,To,Progress,&Blend);
        Cloud->BlendType(To.CloudType,FWeatherState::DensityWeight(Progress,&Blend));
        const bool Completed = Progress>=1.f;
        bTransition = !Completed;
        Notify(Previous);
        if (Completed) OnWeatherTransitionCompleted.Broadcast(Current);
    }
    const FVector Base(0,0,Current.CloudBaseHeightM);
    Cloud->Advance(Wind->Sample(Current,Base,Elapsed,Time->Clock.RandomSeed),Sim);
    if (Cloud->UpperCoverage>0.f)
        Cloud->UpperAdvectionM+=Wind->Sample(Current,FVector(0,0,Cloud->UpperBottom(Current)),Elapsed,Time->Clock.RandomSeed)*Sim;
    Environment->Accumulation.Integrate(Current,Sim);
    const float OldElevation = Time->SunElevation;
    if (OldUTC.GetTicks()/ETimespan::TicksPerSecond!=Time->Clock.DateTimeUTC.GetTicks()/ETimespan::TicksPerSecond)
    {
        Time->Calculate();
        OnTimeChanged.Broadcast(Time->Clock.DateTimeUTC);
        if (OldElevation<0 && Time->SunElevation>=0) OnSunrise.Broadcast(Time->Clock.DateTimeUTC);
        if (OldElevation>=0 && Time->SunElevation<0) OnSunset.Broadcast(Time->Clock.DateTimeUTC);
    }
    SkyIn -= Seconds;
    if (SkyIn<=0.f || bTransition || Previous.CloudCoverage!=Current.CloudCoverage)
    {
        Lighting();
        SkyIn = .25f;
    }
    Cloud->Flash = Lightning->Intensity();
    Cloud->Apply(Volume,Current,Quality);
}

void ADynamicWeatherActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Time->Clock.bPaused && Provider.GetObject() && (PollIn-=DeltaSeconds)<=0.f)
    {
        PollIn = FMath::Max(.5f,PollSeconds);
        FWeatherState Next;
        EWeatherSource Origin;
        if (IWeatherProvider::Execute_SampleWeather(Provider.GetObject(),Time->Clock.DateTimeUTC,Time->Location,Next,Origin))
        {
            SetWeatherState(Next,FMath::Min(5.f,PollIn));
            Source = Origin;
        }
    }
    AdvanceWeather(DeltaSeconds);
    UpdateEffects(DeltaSeconds);
}

void ADynamicWeatherActor::TriggerLightning(FVector WorldPosition)
{
    Lightning->Strike = WorldPosition;
    Lightning->Age = 0;
    Cloud->FlashPosition = LocalMeters(WorldPosition);
    Cloud->FlashPosition.Z = FMath::Max(Cloud->FlashPosition.Z,double(Current.CloudBaseHeightM));
    Cloud->FlashRadiusM = Lightning->RadiusM;
    BuildBolt(WorldPosition);
    if (!Audio->Voices.IsEmpty())
        Audio->Pending.Add(Audio->ThunderDelay(Precipitation->LastCamera,WorldPosition,Lightning->SoundSpeedMPS));
    OnLightningStrike.Broadcast(WorldPosition);
}

void ADynamicWeatherActor::UpdateEffects(float Delta)
{
    auto* Camera = UGameplayStatics::GetPlayerCameraManager(this,0);
    const FVector Eye = Camera ? Camera->GetCameraLocation() : GetActorLocation();
    UpdateParticles(Delta,Eye);
    Audio->Mix(Current,Eye,Delta);
    if (Optics)
    {
        const float Rain=Current.RainRateMMPerHour>0 ? GetWeatherAtLocation(Eye).RainRateMMPerHour : 0.f;
        if (!Time->Clock.bPaused)
            Precipitation->LensWater=FMath::Clamp(Precipitation->LensWater+Delta*(.024f*Rain-.048f),0.f,.85f);
        const auto& SunVector=Time->ToSun;
        const auto& MoonVector=Time->ToMoon;
        const float Cover=FMath::Clamp(Current.CloudCoverage*Current.CloudDensity*1.4f,0.f,1.f);
        Optics->SetVectorParameterValue(TEXT("SunDir"),FLinearColor(SunVector.X,SunVector.Y,SunVector.Z,(1-Cover)*FMath::Min(Rain*.4f,1.f)));
        Optics->SetVectorParameterValue(TEXT("MoonDir"),FLinearColor(MoonVector.X,MoonVector.Y,MoonVector.Z,Time->MoonIllumination));
        Optics->SetVectorParameterValue(TEXT("SkyData"),FLinearColor(Time->Sidereal,FMath::DegreesToRadians(Time->Location.Latitude),Cover,StarIntensity));
        Optics->SetVectorParameterValue(TEXT("Lens"),FLinearColor(bLensDrops ? Precipitation->LensWater : 0.f,Elapsed,Current.WindVelocityMPS.X,0));
        const FVector UV=(LocalMeters(Eye)-Cloud->AdvectionM)/FMath::Max(100.f,Cloud->MapExtentM)+FVector(Cloud->MapSeed);
        Optics->SetVectorParameterValue(TEXT("Overlay"),FLinearColor(int(Overlay),UV.X,UV.Y,Eye.Z));
        Post->SetVisibility(Time->SunElevation<1.f || Precipitation->LensWater>0 || Rain>0 || Overlay!=EWeatherOverlay::None);
    }
    if (Collection)
    {
        auto* MPC = GetWorld()->GetParameterCollectionInstance(Collection);
        const auto& S = Environment->Accumulation;
        MPC->SetVectorParameterValue(TEXT("Surface"),FLinearColor(S.Wetness,S.PuddleAmount,S.SnowDepthM,S.IceAmount));
        MPC->SetVectorParameterValue(TEXT("Climate"),FLinearColor(Current.RainRateMMPerHour,Current.SnowRateMMPerHour,Current.TemperatureC,Elapsed));
        MPC->SetVectorParameterValue(TEXT("Wind"),FLinearColor(GetWindVelocityAtLocation(Eye)));
    }
    if (!Time->Clock.bPaused && Lightning->Advance(Delta,Current.LightningRatePerMinute))
    {
        const float Angle = Lightning->Random.FRand()*UE_TWO_PI;
        FVector Target=Eye+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*Lightning->DistanceM*DW::CmPerM;
        Target.Z=GetActorLocation().Z;
        const FVector CloudBase=Target+FVector(0,0,Current.CloudBaseHeightM*DW::CmPerM);
        FHitResult Ground;
        if (Lightning->Random.FRand()<.26f) Target=CloudBase+FVector(0,0,Current.CloudThicknessM*20.);
        else if (GetWorld()->LineTraceSingleByChannel(Ground,CloudBase,Target-FVector(0,0,200000),ECC_Visibility))
            Target=Ground.ImpactPoint;
        TriggerLightning(Target);
    }
    if (bDebug)
    {
        const FVector WindVector = GetWindVelocityAtLocation(Eye);
        DrawDebugDirectionalArrow(GetWorld(),Eye+FVector(300,0,0),Eye+FVector(300,0,0)+WindVector*50.,36,FColor::Cyan,false,.15);
        DrawDebugString(GetWorld(),Eye+FVector(400,0,100),FString::Printf(TEXT("Cloud %.2f  Base %.0f Top %.0f  Vis %.0f  Rain %.1f  Wet %.2f  Snow %.3f"),
            GetCloudDensityAtLocation(Eye),Current.CloudBaseHeightM,Current.CloudBaseHeightM+Current.CloudThicknessM,
            Current.VisibilityM,GetPrecipitationAtLocation(Eye),Environment->Accumulation.Wetness,Environment->Accumulation.SnowDepthM),nullptr,FColor::White,.1f);
    }
}
