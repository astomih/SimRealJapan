#include "WeatherComponents.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/OrthoMatrix.h"

void UWeatherPrecipitationComponent::BindShelterMaterial(UMaterialInstanceDynamic* Material)
{
    if (!Material) return;
    Bound.AddUnique(Material);
    ApplyGrid(Material);
}

void UWeatherPrecipitationComponent::DiscoverSurfaces()
{
    if (!FApp::CanEverRender() || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        auto* Mesh=It->GetStaticMeshComponent();
        if (Mesh && Mesh->ComponentHasTag(TEXT("WeatherSurface")))
            BindShelterMaterial(Mesh->CreateDynamicMaterialInstance(0));
    }
}

void UWeatherPrecipitationComponent::ApplyGrid(UMaterialInstanceDynamic* MID) const
{
    if (RoofDepth) MID->SetTextureParameterValue(TEXT("RoofDepth"),RoofDepth);
    MID->SetVectorParameterValue(TEXT("RoofGrid"),FLinearColor(RoofOrigin.X,RoofOrigin.Y,RoofOrigin.Z,RoofSpanCm));
}

void UWeatherPrecipitationComponent::UpdateBindings()
{
    for (int I=Bound.Num()-1; I>=0; --I)
    {
        if (auto* MID=Bound[I].Get()) ApplyGrid(MID);
        else Bound.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
}

void UWeatherPrecipitationComponent::RefreshShelter(FVector Eye,double Radius,EWeatherQuality Quality,float Delta,bool Active)
{
    if (!Active || !bCaptureShelter || Quality<EWeatherQuality::High || !FApp::CanEverRender())
    {
        if (RoofSpanCm>0)
        {
            RoofSpanCm=0.f;
            UpdateBindings();
        }
        return;
    }
    constexpr int Resolution[]={0,0,256,512,1024};
    const int Size=Resolution[int(Quality)];
    const float Span=Radius*3.f;
    const double Height=FMath::Max(20.f,CheckHeightM)*DW::CmPerM;
    Age+=Delta;
    const double Offset=FVector::DistSquared2D(Eye,RoofOrigin);
    const bool Moved=Offset>FMath::Square(Radius*.22) || FMath::Abs(Eye.Z+Height-RoofOrigin.Z)>Radius*.45;
    if (RoofSpanCm==Span && RoofDepth && RoofDepth->SizeX==Size && Age<FMath::Max(.1f,ShelterRefreshSeconds)
        && (!Moved || (Age<.09f && Offset<FMath::Square(Radius*.5)))) return;
    if (!Capture)
    {
        Capture=NewObject<USceneCaptureComponent2D>(GetOwner(),NAME_None,RF_Transient);
        Capture->ProjectionType=ECameraProjectionMode::Orthographic;
        Capture->CaptureSource=SCS_SceneDepth;
        Capture->bCaptureEveryFrame=false;
        Capture->bCaptureOnMovement=false;
        Capture->bAutoCalculateOrthoPlanes=false;
        Capture->bUpdateOrthoPlanes=false;
        Capture->bUseCustomProjectionMatrix=true;
        Capture->ShowFlags.SetDynamicShadows(false);
        Capture->ShowFlags.SetAtmosphere(false);
        Capture->ShowFlags.SetFog(false);
        Capture->ShowFlags.SetVolumetricFog(false);
        Capture->ShowFlags.SetTranslucency(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->HideActorComponents(GetOwner());
        Capture->RegisterComponent();
    }
    if (!RoofDepth || RoofDepth->SizeX!=Size)
    {
        RoofDepth=NewObject<UTextureRenderTarget2D>(this);
        RoofDepth->Filter=TF_Nearest;
        RoofDepth->ClearColor=FLinearColor::Black;
        RoofDepth->InitCustomFormat(Size,Size,PF_R32_FLOAT,true);
        RoofDepth->UpdateResourceImmediate(true);
        Capture->TextureTarget=RoofDepth;
    }
    RoofSpanCm=Span;
    // 正射影の右が +X、画像の下が +Y。移動時の境界の揺れをテクセル単位で抑える。
    const double Pixel=Span/Size;
    RoofOrigin=FVector(FMath::GridSnap(Eye.X,Pixel),FMath::GridSnap(Eye.Y,Pixel),Eye.Z+Height);
    Capture->SetWorldLocationAndRotation(RoofOrigin,FRotator(-90,-90,0));
    Capture->OrthoWidth=Span;
    Capture->CustomProjectionMatrix=FReversedZOrthoMatrix(Span*.5,Span*.5,1./(Height+2.*Radius),0.);
    Capture->CaptureScene();
    ++CaptureCount;
    Age=0;
    UpdateBindings();
}
