#include "RideGameMode.h"
#include "JapanNavigator.h"
#include "CesiumGeoreference.h"
#include "Cesium3DTileset.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CustomWaterMeshComponent.h"
#include "WaterActor.h"
#include "Materials/MaterialInstanceDynamic.h"

void ARideController::BeginPlacement()
{
    if (IsPlacing()) return;
    MapCamera = GetWorld()->SpawnActor<ACameraActor>();
    if (!MapCamera) return;
    MapCamera->GetCameraComponent()->bConstrainAspectRatio = false;
    MapCamera->GetCameraComponent()->FieldOfView = 70.f;
    SetFreeInput(false);
    FindSurfaces();
    const ERide Type = static_cast<ERide>(Selection);
    FRideDynamics Default;
    Default.Reset(Type);
    Cursor = {};
    if (!Navigator->bExploring)
    {
        Cursor.Point = Default.Position;
        Cursor.Yaw = Default.Attitude.Yaw;
    }
    else if (Navigator->Current.Code == TEXT("13101"))
    {
        // 区役所の屋上を避け、選択カーソルを北側の道路または東京湾に置く。
        if (Type == ERide::Kei || Type == ERide::Train)
        {
            Cursor.Point.Y = -54.;
            Cursor.Yaw = 28.;
        }
        else if (Type == ERide::Ferry)
        {
            Cursor.Point = FVector(1720.,8900.,0.);
        }
    }
    if (Type == ERide::Jet) Cursor.Clearance = 520.;
    if (Type == ERide::Train && Navigator->bExploring) Cursor.Clearance = 8.;
    if (IsDriving() && Ride.Kind==Type && bCustomStart) Cursor = Departure;
    Zoom = Type == ERide::Jet ? 1600. : Type == ERide::Train ? 1200. : 650.;
    CheckPlacement();
    SetViewTarget(MapCamera);
}

void ARideController::EndPlacement()
{
    if (!MapCamera) return;
    if (IsDriving()) SetViewTarget(ChaseCamera);
    else if (GetPawn()) SetViewTarget(GetPawn());
    MapCamera->Destroy();
    MapCamera = nullptr;
    StartError.Reset();
}

FVector ARideController::MarkerLLH() const
{
    auto* Geo = ACesiumGeoreference::GetDefaultGeoreference(GetWorld());
    return Geo ? Geo->TransformUnrealPositionToLongitudeLatitudeHeight(Cursor.Point*100.) : FVector::ZeroVector;
}

void ARideController::CheckPlacement()
{
    const ERide Type = static_cast<ERide>(Selection);
    const bool bLocal = Navigator->bExploring;
    const bool bShip = Type==ERide::Ferry;
    StartError.Reset();
    double Ground = -1.;
    if (bLocal)
    {
        if (!Navigator->GroundAt(Cursor.Point,Ground))
        {
            Ground = Cursor.Point.Z - Cursor.Clearance;
            StartError = TEXT("地形を取得できません。読み込みを待つか、地点を移動してください");
        }
    }
    else
    {
        const bool bLand = OnLand(Cursor.Point);
        if (!bLand) Ground = Water.IsValid() ? Water->GetActorLocation().Z*.01 : -3.2;
        if (bShip && bLand) StartError = TEXT("フェリーは水面に配置してください");
        if (!bShip && Type!=ERide::Jet && !bLand) StartError = TEXT("陸地を選んでください");
    }
    if (bShip && !Water.IsValid()) StartError = TEXT("CustomWater が見つかりません");
    if (StartError.IsEmpty() && Type!=ERide::Jet)
    {
        // Reject a pin inside a streamed building rather than spawning on the roof.
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(RideBuildings),true);
        if (Vehicle) Params.AddIgnoredActor(Vehicle);
        const FVector Base(Cursor.Point.X*100.,Cursor.Point.Y*100.,(Ground + Cursor.Clearance + .65)*100.);
        if (GetWorld()->LineTraceSingleByChannel(Hit,Base+FVector(0,0,70000.),Base,ECC_Visibility,Params)
            && Cast<ACesium3DTileset>(Hit.GetActor()))
            StartError = TEXT("建物を避けて、開けた場所に移動してください");
    }
    if (bShip && StartError.IsEmpty())
    {
        const FVector Bow = FRotator(0,Cursor.Yaw,0).Vector()*24.;
        for (const auto& Point : {Cursor.Point+Bow,Cursor.Point-Bow})
        {
            double Z;
            if (bLocal ? (!Navigator->GroundAt(Point,Z) || FMath::Abs(Z-Ground)>.85) : OnLand(Point))
                StartError = TEXT("船首と船尾が収まる広い水面を選んでください");
        }
    }
    const double Offset = Type==ERide::Kei ? .04 : Type==ERide::Train ? .32 : bShip && bLocal ? .55 : 0.;
    if (StartError.IsEmpty() || !bLocal) Cursor.Point.Z = Ground + Cursor.Clearance + Offset;
    if (Type == ERide::Train) Zoom = FMath::Max(Zoom,Cursor.Clearance+35.);
    MapCamera->SetActorLocationAndRotation(FVector(Cursor.Point.X,Cursor.Point.Y,Ground+Zoom)*100.,
        FRotator(-90.,-90.,0.));
}

void ARideController::UpdatePlacement(float Dt)
{
    auto Press = [&](FKey Pad,FKey Key) { return WasInputKeyJustPressed(Pad) || WasInputKeyJustPressed(Key); };
    auto Held = [&](FKey Key) { return IsInputKeyDown(Key) ? 1. : 0.; };
    auto Axis = [&](FKey Key) {
        const double V = GetInputAnalogKeyState(Key);
        return FMath::Abs(V) < .14 ? 0. : V;
    };
    if (Press(EKeys::Gamepad_FaceButton_Right,EKeys::BackSpace) || Press(EKeys::Gamepad_FaceButton_Top,EKeys::Tab))
    {
        EndPlacement();
        bStickHeld = true;
        return;
    }
    const double Time = FMath::Clamp<double>(Dt,0.,.1);
    const double Scale = Axis(EKeys::Gamepad_LeftTriggerAxis) - Axis(EKeys::Gamepad_RightTriggerAxis)
        + Held(EKeys::Down) - Held(EKeys::Up);
    Zoom = FMath::Clamp(Zoom * FMath::Exp(1.75*Scale*Time),35.,8500.);
    const double X = Axis(EKeys::Gamepad_LeftX)+Held(EKeys::D)-Held(EKeys::A);
    const double Y = -Axis(EKeys::Gamepad_LeftY)+Held(EKeys::S)-Held(EKeys::W);
    Cursor.Point += FVector(X,Y,0.).GetClampedToMaxSize(1.)*(Zoom*.62*Time);
    const bool Local = Navigator->bExploring;
    Cursor.Point.X = FMath::Clamp(Cursor.Point.X,Local ? -18000. : -7950.,Local ? 18000. : 9950.);
    Cursor.Point.Y = FMath::Clamp(Cursor.Point.Y,Local ? -18000. : -4950.,Local ? 18000. : 12450.);
    const double Turn = Axis(EKeys::Gamepad_RightX)+Held(EKeys::E)-Held(EKeys::Q);
    Cursor.Yaw = FRotator::NormalizeAxis(Cursor.Yaw + Turn*90.*Time);
    const ERide Type = static_cast<ERide>(Selection);
    if (Type==ERide::Jet || Type==ERide::Train)
    {
        const bool Jet = Type==ERide::Jet;
        const int Change = int(Press(EKeys::Gamepad_DPad_Up,EKeys::PageUp)) - int(Press(EKeys::Gamepad_DPad_Down,EKeys::PageDown));
        Cursor.Clearance = FMath::Clamp(Cursor.Clearance + Change*(Jet ? 100. : 2.),Jet ? 20. : 0.,Jet ? 5020. : 200.);
    }
    CheckPlacement();
    if (Press(EKeys::Gamepad_FaceButton_Bottom,EKeys::Enter) && StartError.IsEmpty())
        if (!StartRide(Type,&Cursor)) StartError = TEXT("乗り物を生成できませんでした");
}

void ARideController::PlaceWater(UMaterialInterface* Material)
{
    WaterHome = Water->GetActorLocation();
    OriginalWater = Water->WaterMaterial;
    WaterMobility = Water->WaterMesh->Mobility;
    Water->WaterMesh->SetMobility(EComponentMobility::Movable);
    Water->SetActorLocation(Departure.Point*100.);
    Water->WaterMaterial = Material;
    if (auto* MID = Water->GetWaterMaterialInstance())
        MID->SetVectorParameterValue(TEXT("LocalWaterCenter"),FLinearColor(Departure.Point.X*100.,Departure.Point.Y*100.,Departure.Point.Z*100.));
    Water->WaterMesh->MarkWaterMeshGridDirty();
    Water->Update();
    Water->SetActorHiddenInGame(false);
}

void ARideController::RestoreWater()
{
    if (!OriginalWater) return;
    if (Water.IsValid())
    {
        Water->SetActorHiddenInGame(true);
        Water->WaterMaterial = OriginalWater;
        Water->SetActorLocation(WaterHome);
        Water->WaterMesh->SetMobility(WaterMobility);
        Water->WaterMesh->MarkWaterMeshGridDirty();
        Water->Update();
    }
    OriginalWater = nullptr;
}
