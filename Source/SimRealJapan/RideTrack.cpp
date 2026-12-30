#include "RideGameMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

void ARideController::CreateTrack()
{
    Track = GetWorld()->SpawnActor<AActor>();
    if (!Track) return;
    auto* Root = NewObject<USceneComponent>(Track);
    Track->SetRootComponent(Root);
    Root->RegisterComponent();
    if (bCustomStart)
        Track->SetActorLocationAndRotation(Ride.RailFrame.GetLocation()*100.,Ride.RailFrame.GetRotation());
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto Strip = [&](double Radius,double Offset,double Spacing,double Length,double Width,
                     double Z,double Height,const TCHAR* Material,bool bRoadSurface=false)
    {
        auto* Mesh = NewObject<UInstancedStaticMeshComponent>(Track);
        Mesh->SetupAttachment(Root);
        Mesh->SetStaticMesh(Cube);
        // 地面のないマップでは試走路自体を四輪の接地判定に使う。
        if (bRoadSurface && Ride.Kind==ERide::Kei && !Terrain.IsValid())
        {
            Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
            Mesh->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        }
        else Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        const FString Path = FString::Printf(TEXT("/Game/Vehicles/Materials/MI_%s.MI_%s"),Material,Material);
        Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*Path));
        const double Total = FRideDynamics::Length(Radius);
        const int32 Count = FMath::CeilToInt(Total / Spacing);
        TArray<FTransform> Pieces;
        Pieces.Reserve(Count);
        for (int32 I=0; I<Count; ++I)
        {
            double Yaw;
            FVector P = FRideDynamics::Course(I * Total / Count,Radius,Yaw);
            P += FRotator(0,Yaw+90,0).Vector() * Offset;
            P.Z += Z;
            Pieces.Emplace(FRotator(0,Yaw,0),P * 100.,FVector(Length,Width,Height));
        }
        Mesh->AddInstances(Pieces,false,false,false);
        Mesh->RegisterComponent();
    };
    constexpr double Road = FRideDynamics::RoadRadius, Rail = FRideDynamics::RailRadius;
    if (!bCustomStart)
    {
        Strip(Road,0,3.,3.2,10.,.02,.04,TEXT("Tread"),true);
        Strip(Road,1.9,7.,3.,.11,.043,.005,TEXT("Cream"));
    }
    Strip(Rail,0,2.,2.09,3.5,.04,.08,TEXT("Graphite"));
    Strip(Rail,0,.8,.23,2.75,.14,.12,TEXT("Cloth"));
    for (double Side : {-1.,1.})
    {
        if (!bCustomStart) Strip(Road,Side*4.6,2.,2.11,.115,.043,.005,TEXT("Cream"));
        Strip(Rail,Side*.86,1.,1.04,.10,.26,.12,TEXT("Steel"));
    }
}
