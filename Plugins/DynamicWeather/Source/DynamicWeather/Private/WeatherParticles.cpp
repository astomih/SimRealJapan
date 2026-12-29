#include "DynamicWeatherActor.h"
#include "WeatherWaves.h"
#include "Engine/TextureRenderTarget2D.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr int32 MaxImpacts=96;
constexpr double SplashSeconds=.24;
constexpr float Budgets[]={.24f,.55f,1.f,1.55f,2.2f};
}

void ADynamicWeatherActor::InitializeParticles()
{
    if (GetNetMode()==NM_DedicatedServer) return;
    RainFX->SetAsset(LoadObject<UNiagaraSystem>(nullptr,TEXT("/DynamicWeather/Niagara/NS_DWRain.NS_DWRain")));
    SnowFX->SetAsset(LoadObject<UNiagaraSystem>(nullptr,TEXT("/DynamicWeather/Niagara/NS_DWSnow.NS_DWSnow")));
    Splashes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    Splashes->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWSplash.M_DWSplash")));
    Bolt->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    Bolt->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWBolt.M_DWBolt")));
    Impacts.Reserve(MaxImpacts);
    SplashTransforms.Reserve(MaxImpacts);
}

void ADynamicWeatherActor::UpdateParticles(float Delta,FVector Eye)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    Bolt->SetVisibility(Lightning->Intensity()>.075f);
    const FVector Motion=bHasEye ? (Eye-Precipitation->LastCamera)/FMath::Max(.001f,Delta) : FVector::ZeroVector;
    bHasEye=true;
    Precipitation->LastCamera=Eye;
    const bool Wet=Current.RainRateMMPerHour+Current.SnowRateMMPerHour>0;
    if (!Wet && Precipitation->WaveTimeLeft<=0 && !Impacts.Num() && !RainFX->IsActive() && !SnowFX->IsActive()) return;
    const FWeatherState Local=GetWeatherAtLocation(Eye);
    const float Budget=Budgets[int(Quality)];
    const double Radius=FMath::Clamp(Precipitation->RadiusM,3.f,60.f)*DW::CmPerM;
    auto Emit=[&](UNiagaraComponent* FX,float Rate,bool Snow)
    {
        if (!FX->GetAsset()) return;
        if (Rate<=.001f)
        {
            if (FX->IsActive()) FX->DeactivateImmediate();
            return;
        }
        const double Fall=Snow ? 145. : 680.+260.*FMath::Min(1.f,Rate/20.f);
        const double Lead=Snow ? 1.15 : .68;
        const FVector Speed=Local.WindVelocityMPS*DW::CmPerM-FVector(0,0,Fall);
        FX->SetWorldLocation(Eye+(Motion-Speed).GetClampedToMaxSize(Radius/Lead)*Lead);
        FX->SetVariableVec3(TEXT("User.Region"),FVector(2*Radius,2*Radius,Snow ? 700 : 450));
        FX->SetVariableVec3(TEXT("User.Motion"),Speed);
        FX->SetVariableFloat(TEXT("User.Rate"),Budget*(Snow ? 1700.f : 7800.f)*(1-FMath::Exp(-Rate/(Snow ? 2.f : 8.f))));
        if (!FX->IsActive())
        {
            FX->SetRandomSeedOffset(Time->Clock.RandomSeed);
            FX->Activate(true);
        }
        FX->SetPaused(Time->Clock.bPaused);
    };
    Emit(RainFX,Local.RainRateMMPerHour,false);
    Emit(SnowFX,Local.SnowRateMMPerHour,true);
    if (Time->Clock.bPaused) return;
    FWeatherWaveStep Wave;
    const double Grid=FMath::Max(1.f,Precipitation->RippleExtentM)*DW::CmPerM/FWeatherWaveStep::Size;
    const FVector Center(FMath::GridSnap(Eye.X,Grid),FMath::GridSnap(Eye.Y,Grid),0);
    if (Local.RainRateMMPerHour>0)
    {
        Precipitation->DropBudget+=Delta*FMath::Min(300.f,24.f*Local.RainRateMMPerHour)*Budget;
        int Count=FMath::FloorToInt(Precipitation->DropBudget);
        Precipitation->DropBudget-=Count;
        Count=FMath::Min(Count,4+int(Quality)*3);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(DWImpacts),false,this);
        while (Count-->0 && Impacts.Num()<MaxImpacts)
        {
            const double Angle=ImpactRandom.FRand()*UE_TWO_PI;
            const FVector Start=Eye+FVector(FMath::Cos(Angle),FMath::Sin(Angle),0)*ImpactRandom.FRand()*FMath::Min(Radius,1000.);
            FHitResult Hit;
            if (GetWorld()->LineTraceSingleByChannel(Hit,Start,Start-FVector(0,0,1500),ECC_Visibility,Query)
                && Hit.ImpactNormal.Z>.35 && !IsLocationSheltered(Hit.ImpactPoint+Hit.ImpactNormal*2.))
            {
                Impacts.Add({Hit.ImpactPoint,Hit.ImpactNormal,0.});
                if (Wave.Count<FWeatherWaveStep::Capacity)
                {
                    const FVector P=(Hit.ImpactPoint-Center)/Grid+FVector(FWeatherWaveStep::Size*.5);
                    Wave.Impulses[Wave.Count++]=FVector4f(P.X,P.Y,FMath::Min(.5f,.12f+.02f*Local.RainRateMMPerHour),0);
                }
                OnRainImpact.Broadcast(Hit.ImpactPoint,Local.RainRateMMPerHour);
            }
        }
    }
    if (Wave.Count) Precipitation->WaveTimeLeft=3.f;
    if (Precipitation->WaveTimeLeft>0)
    {
        Precipitation->WaveTimeLeft-=Delta;
        if (Quality>=EWeatherQuality::High && GetWorld()->GetFeatureLevel()>=ERHIFeatureLevel::SM5 && FApp::CanEverRender())
        {
            if (!Precipitation->RippleHeight)
            {
                auto Make=[this]()
                {
                    auto* T=NewObject<UTextureRenderTarget2D>(this);
                    T->bSupportsUAV=true;
                    T->ClearColor=FLinearColor::Black;
                    T->InitCustomFormat(FWeatherWaveStep::Size,FWeatherWaveStep::Size,PF_G16R16F,true);
                    T->UpdateResourceImmediate(true);
                    return T;
                };
                Precipitation->RippleHeight=Make();
                Precipitation->RippleSpare=Make();
            }
            const FVector Scroll=((Center-Precipitation->RippleCenter)/Grid).BoundToCube(FWeatherWaveStep::Size);
            Wave.Offset=FIntPoint(FMath::RoundToInt(Scroll.X),FMath::RoundToInt(Scroll.Y));
            Precipitation->RippleCenter=Center;
            Wave.Dispatch(Precipitation->RippleHeight->GameThread_GetRenderTargetResource(),
                Precipitation->RippleSpare->GameThread_GetRenderTargetResource());
            Swap(Precipitation->RippleHeight,Precipitation->RippleSpare);
        }
    }
    if (Impacts.IsEmpty()) return;
    if (!Splashes->GetInstanceCount())
    {
        SplashTransforms.Init(FTransform(FQuat::Identity,Eye,FVector::ZeroVector),MaxImpacts);
        Splashes->AddInstances(SplashTransforms,false,true,false);
    }
    for (int32 I=Impacts.Num()-1; I>=0; --I)
        if ((Impacts[I].Age+=Delta)>SplashSeconds) Impacts.RemoveAtSwap(I,1,EAllowShrinking::No);
    for (int32 I=0; I<MaxImpacts; ++I)
    {
        if (I>=Impacts.Num())
        {
            SplashTransforms[I]=FTransform(FQuat::Identity,Eye,FVector::ZeroVector);
            continue;
        }
        const auto& Hit=Impacts[I];
        const double T=Hit.Age/SplashSeconds;
        SplashTransforms[I]=FTransform(FRotationMatrix::MakeFromZ(Hit.Up).ToQuat(),
            Hit.Position+Hit.Up*(.6+14.*T*(1.-T)),FVector(.035+.21*T));
    }
    Splashes->BatchUpdateInstancesTransforms(0,SplashTransforms,true,true,true);
    Splashes->SetVisibility(!Impacts.IsEmpty());
}

void ADynamicWeatherActor::BuildBolt(FVector End)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    Bolt->ClearInstances();
    TArray<FTransform> Segments;
    const auto Branch=[&](auto&& Self,FVector A,FVector B,int Depth,float Width)->void
    {
        const double Length=FVector::Distance(A,B);
        if (Depth==0)
        {
            Segments.Emplace(FRotationMatrix::MakeFromZ(B-A).ToQuat(),(A+B)*.5,FVector(Width,Width,Length/DW::CmPerM+.01));
            return;
        }
        const FVector Mid=(A+B)*.5+Lightning->Random.VRand()*Length*.165;
        Self(Self,A,Mid,Depth-1,Width);
        Self(Self,Mid,B,Depth-1,Width*.96f);
        if (Depth>=3 && Lightning->Random.FRand()<.21f)
            Self(Self,Mid,Mid+(B-A)*.28+Lightning->Random.VRand()*Length*.35,Depth-2,Width*.43f);
    };
    const double BaseZ=GetActorLocation().Z+Current.CloudBaseHeightM*DW::CmPerM;
    const FVector Start(End.X+23000,End.Y-14000,FMath::Max(BaseZ,End.Z)+Current.CloudThicknessM*30.);
    Branch(Branch,Start,End,4+int(Quality),1.4f);
    Bolt->AddInstances(Segments,false,true,false);
    Bolt->SetVisibility(true);
}
