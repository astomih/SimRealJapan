#include "RideGameMode.h"
#include "JapanNavigator.h"
#include "CarChassis.h"
#include "Cesium3DTileset.h"
#include "Misc/ScopeExit.h"
#include "MovingVehicle.h"
#include "WaterActor.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

ARideGameMode::ARideGameMode()
{
    PlayerControllerClass = ARideController::StaticClass();
    HUDClass = ARideHUD::StaticClass();
}

ARideController::ARideController()
{
    Navigator = CreateDefaultSubobject<UJapanNavigator>(TEXT("JapanNavigator"));
}

void ARideController::GoToCity(const FString& Prefecture, const FString& Municipality)
{
    if (!Navigator->GoToMunicipality(Prefecture,Municipality)) ClientMessage(Navigator->Error);
}

void ARideController::TokyoStation()
{
    Navigator->ReturnToTokyo();
}

void ARideController::TokyoTestCourse()
{
    Navigator->RestoreLocalScene();
}

void ARideController::SetFreeInput(bool bFree)
{
    if (APawn* FreePawn = GetPawn())
    {
        if (bFree) FreePawn->EnableInput(this);
        else
        {
            FreePawn->DisableInput(this);
            if (auto* Movement = FreePawn->GetMovementComponent()) Movement->StopMovementImmediately();
        }
    }
}

void ARideController::ToggleMenu()
{
    bMenu = !bMenu;
    bStickHeld = true;
    if (!IsDriving()) SetFreeInput(!bMenu);
}

void ARideController::Leave()
{
    EndPlacement();
    RestoreWater();
    bCustomStart = false;
    bMenu = false;
    if (GetPawn()) SetViewTarget(GetPawn());
    SetFreeInput(true);
    if (IsValid(Vehicle)) Vehicle->Destroy();
    if (IsValid(ChaseCamera)) ChaseCamera->Destroy();
    if (IsValid(Track)) Track->Destroy();
    Chassis = nullptr;
    Vehicle = nullptr;
    ChaseCamera = nullptr;
    Track = nullptr;
}

void ARideController::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Reason == EEndPlayReason::Destroyed) Leave();
    else RestoreWater();
    Super::EndPlay(Reason);
}

bool ARideController::Select(ERide Type)
{
    if (Type >= ERide::Count) return false;
    if (Navigator->bExploring)
    {
        Selection = static_cast<int32>(Type);
        BeginPlacement();
        return IsPlacing();
    }
    return StartRide(Type,nullptr);
}

bool ARideController::StartRide(ERide Type, const FRideStart* Start)
{
    static const TCHAR* Assets[] = {TEXT("Kei"),TEXT("Train"),TEXT("Ferry"),TEXT("Jet")};
    if (Type >= ERide::Count) return false;
    const TCHAR* Name = Assets[static_cast<int32>(Type)];
    const FString Path = FString::Printf(TEXT("/Game/Vehicles/BP_%s.BP_%s_C"),Name,Name);
    UClass* Class = LoadClass<AMovingVehicle>(nullptr,*Path);
    if (!Class) return false;
    FindSurfaces();
    UMaterialInterface* LocalWater = nullptr;
    if (Navigator->bExploring && Type==ERide::Ferry)
    {
        LocalWater = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Vehicles/FX/M_LocalWater.M_LocalWater"));
        if (!Water.IsValid() || !LocalWater) return false;
    }

    UWorld* World = GetWorld();
    AMovingVehicle* NewVehicle = World->SpawnActor<AMovingVehicle>(Class);
    if (!NewVehicle) return false;
    if (!IsValid(ChaseCamera)) ChaseCamera = World->SpawnActor<ACameraActor>();
    if (!ChaseCamera)
    {
        NewVehicle->Destroy();
        return false;
    }
    EndPlacement();
    if (IsValid(Vehicle)) Vehicle->Destroy();
    RestoreWater();
    if (IsValid(Track)) Track->Destroy();
    Track = nullptr;
    bCustomStart = Start != nullptr;
    if (Start) Departure = *Start;
    if (LocalWater) PlaceWater(LocalWater);
    Vehicle = NewVehicle;
    CarView = ECarView::Chase;
    Chassis = nullptr;
    if (Type == ERide::Kei)
    {
        Chassis = NewObject<UCarChassis>(Vehicle,NAME_None,RF_Transient);
        Chassis->RegisterComponent();
    }
    ChaseCamera->GetCameraComponent()->bConstrainAspectRatio = false;
    ChaseCamera->GetCameraComponent()->FieldOfView = 70.f;
    Selection = static_cast<int32>(Type);
    bMenu = false;
    Ride.Kind = Type;
    SetFreeInput(false);
    ResetRide();
    if (Type == ERide::Train || (Type == ERide::Kei && !Start)) CreateTrack();
    SetViewTarget(ChaseCamera);
    return true;
}

void ARideController::FindSurfaces()
{
    UWorld* World = GetWorld();
    if (!Water.IsValid())
        for (TActorIterator<AWaterActor> It(World); It; ++It) { Water = *It; break; }
    Terrain.Reset();
    if (Navigator->bExploring) return;
    for (TActorIterator<AStaticMeshActor> It(World); It; ++It)
    {
        UStaticMeshComponent* Component = It->GetStaticMeshComponent();
        if (Component && Component->GetStaticMesh() && Component->GetStaticMesh()->GetName() == TEXT("TokyoLand"))
        {
            Terrain = Component;
            break;
        }
    }
}

void ARideController::ResetRide()
{
    Ride.Reset(Ride.Kind);
    if (bCustomStart)
    {
        const FQuat Turn = FRotator(0.,Departure.Yaw-Ride.Attitude.Yaw,0.).Quaternion();
        if (Ride.Kind==ERide::Train)
            Ride.RailFrame = FTransform(Turn,Departure.Point-Turn.RotateVector(Ride.Position));
        Ride.Position = Departure.Point;
        Ride.Attitude.Yaw = Departure.Yaw;
    }
    if (Chassis)
    {
        Chassis->ResetCar(Ride,[this](const FVector& P, double& Z) { return RoadAt(P,Z); });
        Vehicle->SetSuspension(Chassis->TravelCm);
    }
    Orbit = 0;
    Elevation = 0;
    Vehicle->SetActorLocationAndRotation(Ride.Position * 100.,Ride.Attitude);
    Vehicle->ResetTravel();
    Vehicle->FrontSteerDegrees = 0;
    Vehicle->ThrottleInput = Vehicle->BrakeInput = 0;
    Vehicle->bWheelsOnGround = Ride.bGrounded;
    Follow();
}

bool ARideController::OnLand(FVector Position) const
{
    if (!Terrain.IsValid()) return false;
    const FVector P(Position.X * 100., Position.Y * 100., Terrain->GetComponentLocation().Z);
    const FVector Up(0,0,500.);
    FHitResult Hit;
    return Terrain->LineTraceComponent(Hit,P+Up,P-Up,FCollisionQueryParams(SCENE_QUERY_STAT(RideLand),true));
}

bool ARideController::RoadAt(const FVector& Point, double& Height) const
{
    if (Navigator->bExploring)
    {
        if (!Navigator->GroundAt(Point,Height)) return false;
        Height += .04;
        return true;
    }
    // 東京のコースは地表より 4 cm 高い。衝突判定付きの坂道はその上面を使う。
    FHitResult Hit;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(CarRoad),true,Vehicle);
    if (Water.IsValid()) Params.AddIgnoredActor(Water.Get());
    const FVector Top = Point*100. + FVector(0.,0.,125.);
    if (GetWorld()->LineTraceSingleByChannel(Hit,Top,Top-FVector(0.,0.,525.),ECC_Visibility,Params)
        && !Cast<ACesium3DTileset>(Hit.GetActor()) && Hit.ImpactNormal.Z > .5)
    {
        Height = Hit.ImpactPoint.Z*.01 + (Hit.GetComponent()==Terrain.Get() ? .04 : 0.);
        return true;
    }
    if (!Terrain.IsValid() || !Terrain->LineTraceComponent(Hit,Top,Top-FVector(0.,0.,525.),Params)) return false;
    Height = Hit.ImpactPoint.Z*.01 + .04;
    return true;
}

void ARideController::Simulate(float Dt, const FRideInput& Input)
{
    if (Chassis)
    {
        Chassis->Drive(Ride,Input,Dt,[this](const FVector& P, double& Z) { return RoadAt(P,Z); });
        Vehicle->SetSuspension(Chassis->TravelCm);
    }
    else
    {
        if (!Water.IsValid())
        {
            TActorIterator<AWaterActor> It(GetWorld());
            if (It) Water = *It;
        }
        auto Surface = [this](FVector P) { return Water.IsValid() ? Water->SurfaceZAt(P * 100.) * .01 : -3.2; };
        const FVector Before = Ride.Position;
        const bool bFerry = Ride.Kind == ERide::Ferry;
        double Ground = -1.;
        if (Ride.Kind==ERide::Jet)
        {
            if (Navigator->bExploring) Navigator->GroundAt(Before,Ground);
            else if (!OnLand(Before)) Ground = Surface(Before);
        }
        Ride.Step(Dt,Input,Surface,Ground);
        if (bFerry && OriginalWater && Water.IsValid())
        {
            if (auto* MID = Water->GetWaterMaterialInstance())
                MID->SetVectorParameterValue(TEXT("LocalWaterCenter"),FLinearColor(Ride.Position.X*100.,Ride.Position.Y*100.,Ride.Position.Z*100.));
        }
        if (Terrain.IsValid() && bFerry)
        {
            const FVector Leading = Ride.Position + FRotator(0,Ride.Attitude.Yaw,0).Vector()
                * (Ride.bReverse ? -1. : 1.) * 24.;
            if (OnLand(Leading))
            {
                Ride.Position.X = Before.X;
                Ride.Position.Y = Before.Y;
                Ride.Speed = Ride.Slip = 0.;
            }
        }
    }
    Vehicle->FrontSteerDegrees = Ride.Steering;
    Vehicle->ThrottleInput = Input.Thrust;
    Vehicle->BrakeInput = Input.Brake;
    Vehicle->bWheelsOnGround = Ride.bGrounded;
    Vehicle->EngineSpeedScale = Ride.Kind == ERide::Jet ? .65 + .004 * Ride.Speed + Input.Thrust * .6 : 1.;
    Vehicle->SetActorLocationAndRotation(Ride.Position * 100.,Ride.Attitude);
    Follow();
}

void ARideController::Follow()
{
    if (CarView != ECarView::Chase)
    {
        struct FMount { FVector Position; double Pitch; float Fov; };
        static const FMount Mounts[] = {
            {{.205,.34,1.36},-7.,97.f},
            {{1.31,0.,1.073},-7.,84.f},
            {{1.81,0.,.46},-1.,92.f}
        };
        const FMount& Mount = Mounts[static_cast<int32>(CarView)-1];
        const FQuat Body = Ride.Attitude.Quaternion();
        const FQuat Look = FRotator(Mount.Pitch-Elevation,Orbit,0.).Quaternion();
        ChaseCamera->GetCameraComponent()->SetFieldOfView(Mount.Fov);
        ChaseCamera->SetActorLocationAndRotation((Ride.Position + Body.RotateVector(Mount.Position))*100.,Body*Look);
        return;
    }
    ChaseCamera->GetCameraComponent()->SetFieldOfView(70.f);
    struct FView { double Distance,Height,Pitch; };
    static constexpr FView Views[] = {{7.,1.1,15.},{29.,2.4,16.},{84.,6.,19.},{65.,4.,13.}};
    const FView View = Views[static_cast<int32>(Ride.Kind)];
    const FVector Aim = Ride.Position + FVector(0,0,View.Height);
    const double Yaw = Ride.Attitude.Yaw + Orbit;
    const double Slope = Chassis ? FMath::RadiansToDegrees(FMath::Asin(
        Ride.Attitude.Quaternion().UnrotateVector(FRotator(0.,Yaw,0.).Vector()).Z)) : 0.;
    const FRotator Look(-FMath::Clamp(View.Pitch + Elevation + Slope,-30.,75.),Yaw,0.);
    ChaseCamera->SetActorLocationAndRotation((Aim - View.Distance * Look.Vector()) * 100., Look);
}

void ARideController::PostProcessInput(float DeltaTime, bool bGamePaused)
{
    Super::PostProcessInput(DeltaTime,bGamePaused);
    if (!IsLocalController() || bGamePaused || !GetWorld()->HasBegunPlay()) return;
    bool bSimulated = false;
    ON_SCOPE_EXIT
    {
        if (!bSimulated && IsValid(Chassis)) Chassis->Suspend();
    };
    auto Press = [&](FKey Pad,FKey Key) { return WasInputKeyJustPressed(Pad) || WasInputKeyJustPressed(Key); };
    auto Held = [&](FKey Key) { return IsInputKeyDown(Key) ? 1. : 0.; };
    auto Axis = [&](FKey Pad) {
        const double Value = GetInputAnalogKeyState(Pad);
        return FMath::Abs(Value) < .09 ? 0. : FMath::Clamp(Value,-1.,1.);
    };
    if (IsPlacing()) { UpdatePlacement(DeltaTime); return; }
    if (!Navigator->bOpen && HandleWeatherInput(DeltaTime)) return;
    const bool bMap = Press(EKeys::Gamepad_Special_Left,EKeys::M);
    if (bMap && !Navigator->bOpen)
    {
        bMenu = false;
        Navigator->Open();
        SetFreeInput(false);
        ListDirection = 0;
        return;
    }
    if (Navigator->bOpen)
    {
        if (bMap || Press(EKeys::Gamepad_FaceButton_Right,EKeys::BackSpace))
        {
            Navigator->bOpen = false;
            if (!IsDriving()) SetFreeInput(true);
            return;
        }
        if (Press(EKeys::Gamepad_FaceButton_Left,EKeys::Home))
        {
            TokyoStation();
            return;
        }
        if (Press(EKeys::Gamepad_FaceButton_Top,EKeys::F)) Navigator->ToggleFilter();
        if (Press(EKeys::Gamepad_DPad_Left,EKeys::Left)) Navigator->bCities = false;
        if (Press(EKeys::Gamepad_DPad_Right,EKeys::Right) && !Navigator->bCities) Navigator->ChangeColumn();
        if (Press(EKeys::Gamepad_LeftShoulder,EKeys::PageUp)) Navigator->Move(-9);
        if (Press(EKeys::Gamepad_RightShoulder,EKeys::PageDown)) Navigator->Move(9);
        const double Vertical = Axis(EKeys::Gamepad_LeftY) + Held(EKeys::Up) + Held(EKeys::Gamepad_DPad_Up)
            - Held(EKeys::Down) - Held(EKeys::Gamepad_DPad_Down);
        const int32 Direction = Vertical > .55 ? -1 : Vertical < -.55 ? 1 : 0;
        ListRepeat -= DeltaTime;
        if (Direction && (Direction != ListDirection || ListRepeat <= 0.))
        {
            Navigator->Move(Direction);
            ListRepeat = Direction == ListDirection ? .095 : .38;
        }
        ListDirection = Direction;
        if (Press(EKeys::Gamepad_FaceButton_Bottom,EKeys::Enter))
        {
            if (!Navigator->bCities) Navigator->ChangeColumn();
            else if (const auto* Place = Navigator->Highlighted()) Navigator->Navigate(*Place);
        }
        return;
    }
    if (Press(EKeys::Gamepad_FaceButton_Top,EKeys::Tab) || WasInputKeyJustPressed(EKeys::Gamepad_Special_Right))
    {
        ToggleMenu();
        return;
    }
    if (Press(EKeys::Gamepad_FaceButton_Right,EKeys::BackSpace))
    {
        if (bMenu) ToggleMenu();
        else if (IsDriving()) Leave();
        return;
    }
    const bool bConfirm = Press(EKeys::Gamepad_FaceButton_Bottom,EKeys::Enter);
    const double Stick = Axis(EKeys::Gamepad_LeftX);
    if (bMenu)
    {
        if (FMath::Abs(Stick) < .35) bStickHeld = false;
        const bool Left = Press(EKeys::Gamepad_DPad_Left,EKeys::Left) || (!bStickHeld && Stick < -.6);
        const bool Right = Press(EKeys::Gamepad_DPad_Right,EKeys::Right) || (!bStickHeld && Stick > .6);
        if (Left || Right)
        {
            const int32 Count = static_cast<int32>(ERide::Count);
            Selection = (Selection + (Left ? -1 : 1) + Count) % Count;
            bStickHeld = true;
        }
        if (Press(EKeys::Gamepad_FaceButton_Left,EKeys::P)) BeginPlacement();
        else if (bConfirm) Select(static_cast<ERide>(Selection));
        return;
    }
    if (!IsDriving()) return;
    if (Press(EKeys::Gamepad_FaceButton_Left,EKeys::R))
    {
        ResetRide();
        return;
    }
    if (Chassis && Press(EKeys::Gamepad_RightShoulder,EKeys::C))
    {
        CarView = static_cast<ECarView>((static_cast<int32>(CarView)+1) % static_cast<int32>(ECarView::Count));
        Orbit = Elevation = 0.;
        PlayerCameraManager->SetGameCameraCutThisFrame();
    }
    if (bConfirm && Ride.Kind != ERide::Jet && FMath::Abs(Ride.Speed) < .25)
    {
        Ride.Speed = 0;
        Ride.bReverse = !Ride.bReverse;
    }
    Orbit = FRotator::NormalizeAxis(Orbit + (Axis(EKeys::Gamepad_RightX) + Held(EKeys::Right) - Held(EKeys::Left)) * 110. * DeltaTime);
    Elevation = FMath::Clamp(Elevation + (Axis(EKeys::Gamepad_RightY) + Held(EKeys::Up) - Held(EKeys::Down)) * 65. * DeltaTime,-18.,60.);
    if (Press(EKeys::Gamepad_RightThumbstick,EKeys::Home)) Orbit = Elevation = 0.;
    FRideInput Input;
    Input.Thrust = FMath::Max(Held(EKeys::W), Axis(EKeys::Gamepad_RightTriggerAxis));
    Input.Brake = FMath::Max(Held(EKeys::S), Axis(EKeys::Gamepad_LeftTriggerAxis));
    Input.Steer = FMath::Clamp(Stick + Held(EKeys::D) - Held(EKeys::A),-1.,1.);
    Input.Pitch = FMath::Clamp(-Axis(EKeys::Gamepad_LeftY) + Held(EKeys::K) - Held(EKeys::I),-1.,1.);
    Input.Rudder = FMath::Clamp(Held(EKeys::Gamepad_RightShoulder) - Held(EKeys::Gamepad_LeftShoulder)
        + Held(EKeys::E) - Held(EKeys::Q),-1.,1.);
    Simulate(DeltaTime,Input);
    bSimulated = true;
}
