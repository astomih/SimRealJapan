#include "DynamicWeatherActor.h"
#include "WeatherWaves.h"
#include "DynamicWeatherSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/TextureRenderTarget2D.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraDataInterfaceArrayFunctionLibrary.h"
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
    auto Bind=[this](UNiagaraComponent* FX,TObjectPtr<UMaterialInstanceDynamic>& MID,const TCHAR* Path)
    {
        if (!MID)
        {
            if (auto* Parent=LoadObject<UMaterialInterface>(nullptr,Path))
                MID=UMaterialInstanceDynamic::Create(Parent,Precipitation);
        }
        if (MID)
        {
            Precipitation->BindShelterMaterial(MID.Get());
            FX->SetVariableMaterial(TEXT("User.WeatherMaterial"),MID.Get());
        }
    };
    Bind(RainFX,Precipitation->RainMaterial,TEXT("/DynamicWeather/Materials/M_DWRain.M_DWRain"));
    Bind(SnowFX,Precipitation->SnowMaterial,TEXT("/DynamicWeather/Materials/M_DWSnow.M_DWSnow"));
    Splashes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane")));
    Splashes->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWSplash.M_DWSplash")));
    Bolt->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
    Bolt->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWBolt.M_DWBolt")));
    Lightning->RibbonSystem=LoadObject<UNiagaraSystem>(nullptr,TEXT("/DynamicWeather/Niagara/NS_DWLightning.NS_DWLightning"));
    Impacts.Reserve(MaxImpacts);
    SplashTransforms.Reserve(MaxImpacts);
}

void ADynamicWeatherActor::UpdateParticles(float Delta,FVector Eye)
{
    if (GetNetMode()==NM_DedicatedServer) return;
    const bool Lit=Lightning->Intensity()>.075f;
    Bolt->SetVisibility(Lit && Bolt->GetInstanceCount()>0);
    for (const auto& Strand : Lightning->Strands)
    {
        if (!Strand->IsActive()) continue;
        if (Lightning->Age>.7f) Strand->DeactivateImmediate();
        else
        {
            Strand->SetVisibility(Lit);
            Strand->SetPaused(Time->Clock.bPaused);
        }
    }
    const FVector Motion=bHasEye ? (Eye-Precipitation->LastCamera)/FMath::Max(.001f,Delta) : FVector::ZeroVector;
    bHasEye=true;
    Precipitation->LastCamera=Eye;
    const bool Wet=Current.RainRateMMPerHour+Current.SnowRateMMPerHour>0;
    const double Radius=FMath::Clamp(Precipitation->RadiusM,3.f,60.f)*DW::CmPerM;
    const auto& Surface=Environment->Accumulation;
    const bool SurfaceActive=Surface.Wetness>0 || Surface.SnowDepthM>0 || Surface.PuddleAmount>0 || Surface.IceAmount>0;
    Precipitation->RefreshShelter(Eye,Radius,Quality,Delta,Wet || SurfaceActive || Overlay==EWeatherOverlay::Shelter);
    if (!Wet && Precipitation->WaveTimeLeft<=0 && !Impacts.Num() && !RainFX->IsActive() && !SnowFX->IsActive()) return;
    FWeatherState Local=GetWeatherAtLocation(Eye);
    const float Budget=Budgets[int(Quality)];
    // 粒子は屋根の外でも生成し、遮蔽された画素だけを深度で除く。
    if (Precipitation->RoofSpanCm>0.f && Wet && LocalMeters(Eye).Z<=Current.CloudBaseHeightM+Current.CloudThicknessM)
    {
        const auto* Sub=GetWorld()->GetSubsystem<UDynamicWeatherSubsystem>();
        if (!Sub || !Sub->SampleZones(Eye).bSheltered)
        {
            const float Mask=Cloud->RainMask(LocalMeters(Eye));
            Local.RainRateMMPerHour=Current.RainRateMMPerHour*Mask;
            Local.SnowRateMMPerHour=Current.SnowRateMMPerHour*Mask;
        }
    }
    auto Emit=[&](UNiagaraComponent* FX,float Rate,bool Snow)
    {
        if (!FX->GetAsset()) return;
        if (Rate<=.001f)
        {
            if (FX->IsActive()) FX->DeactivateImmediate();
            return;
        }
        if (auto* MID=Snow ? Precipitation->SnowMaterial.Get() : Precipitation->RainMaterial.Get())
        {
            const float T=FMath::Sqrt(FMath::Min(1.f,Rate/(Snow ? 10.f : 32.f)));
            const FLinearColor Style=Snow ? FLinearColor(.65f+.35f*T,.28f+.21f*T,0,0) :
                FLinearColor(.22f+.42f*T,.032f+.046f*T,.16f+.33f*T,0);
            MID->SetVectorParameterValue(TEXT("DropStyle"),Style);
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
    for (const auto& Strand:Lightning->Strands) Strand->DeactivateImmediate();
    const bool Ribbons=Lightning->bUseRibbons && Lightning->RibbonSystem && Lightning->RibbonSystem->IsValid();
    const double BaseZ=GetActorLocation().Z+Current.CloudBaseHeightM*DW::CmPerM;
    const bool Intercloud=End.Z>BaseZ;
    const double Bearing=Lightning->Random.FRand()*UE_TWO_PI;
    const double Spread=Intercloud ? Lightning->RadiusM*DW::CmPerM*1.65 : 23000.;
    const FVector Start(End.X+Spread*FMath::Cos(Bearing),End.Y+Spread*FMath::Sin(Bearing),
        Intercloud ? End.Z+Current.CloudThicknessM*6. : BaseZ+Current.CloudThicknessM*30.);
    FRandomStream Noise(Lightning->Random.GetUnsignedInt());
    auto Generate=[&](TArray<FVector>& Points,FVector A,FVector B,int Depth)
    {
        const int Count=1<<Depth;
        Points.SetNumUninitialized(Count+1,EAllowShrinking::No);
        Points[0]=A;
        Points[Count]=B;
        for (int Step=Count; Step>1; Step/=2)
        {
            for (int I=0; I<Count; I+=Step)
            {
                const FVector Left=Points[I],Right=Points[I+Step];
                Points[I+Step/2]=(Left+Right)*.5+Noise.VRand()*FVector::Distance(Left,Right)*.155;
            }
        }
    };
    TArray<FTransform> Segments;
    auto Draw=[&](const TArray<FVector>& Points,int Index,float WidthCm)
    {
        if (Ribbons)
        {
            if (!Lightning->Strands.IsValidIndex(Index))
            {
                auto* FX=NewObject<UNiagaraComponent>(this,NAME_None,RF_Transient);
                FX->SetAutoActivate(false);
                FX->SetAsset(Lightning->RibbonSystem);
                FX->RegisterComponent();
                Lightning->Strands.Add(FX);
            }
            auto* FX=Lightning->Strands[Index].Get();
            FX->SetWorldLocation(Points[0]);
            FX->SetVariableInt(TEXT("User.PointCount"),Points.Num());
            FX->SetVariableFloat(TEXT("User.Width"),WidthCm);
            UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayPosition(FX,TEXT("User.Points"),Points);
            FX->SetVisibility(true);
            FX->Activate(true);
            return;
        }
        for (int I=1; I<Points.Num(); ++I)
        {
            const FVector A=Points[I-1],B=Points[I];
            const double W=WidthCm*.002;
            Segments.Emplace(FRotationMatrix::MakeFromZ(B-A).ToQuat(),(A+B)*.5,FVector(W,W,FVector::Distance(A,B)/DW::CmPerM+.01));
        }
    };
    const int Depth=4+int(Quality);
    Generate(Lightning->Path,Start,End,Depth);
    Draw(Lightning->Path,0,520.f);
    for (int I=1; I<=1+int(Quality); ++I)
    {
        const int K=Noise.RandRange(2,Lightning->Path.Num()*3/4);
        const FVector Origin=Lightning->Path[K];
        const FVector Tip=Origin+(End-Start)*.14+Noise.VRand()*FVector::Distance(Start,End)*.16;
        Generate(Lightning->Branch,Origin,Tip,Depth-2);
        Draw(Lightning->Branch,I,170.f);
    }
    if (!Segments.IsEmpty())
    {
        Bolt->AddInstances(Segments,false,true,false);
        Bolt->SetVisibility(true);
    }
}
