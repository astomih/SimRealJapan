#include "MovingVehicle.h"
#include "VehicleTrails.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AMovingVehicle::AMovingVehicle()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VehicleBody"));
    SetRootComponent(Body);
    Body->SetMobility(EComponentMobility::Movable);
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetCanEverAffectNavigation(false);
}

void AMovingVehicle::BuildParts()
{
    for (UStaticMeshComponent* Old : MovingParts)
        if (IsValid(Old)) Old->DestroyComponent();
    MovingParts.Reset();
    Body->SetStaticMesh(BodyMesh);
    for (const FTransportRotor& Rotor : Rotors)
    {
        auto* Part = NewObject<UStaticMeshComponent>(this);
        Part->CreationMethod = EComponentCreationMethod::UserConstructionScript;
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetupAttachment(Body);
        Part->SetStaticMesh(Rotor.Mesh);
        Part->SetRelativeLocation(Rotor.PivotCm);
        Part->RegisterComponent();
        MovingParts.Add(Part);
    }
    Angles.Init(0., Rotors.Num());
}

void AMovingVehicle::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildParts();
}

void AMovingVehicle::BeginPlay()
{
    Super::BeginPlay();
    if (BodyMesh && GetNetMode() != NM_DedicatedServer)
    {
        static const TCHAR* Names[] = {TEXT("SM_Kei_Body"),TEXT("SM_Train_Body"),TEXT("SM_Ferry_Body"),TEXT("SM_Jet_Body")};
        for (int32 I=0; I<UE_ARRAY_COUNT(Names); ++I)
        {
            if (BodyMesh->GetName() != Names[I]) continue;
            Trails = NewObject<UVehicleTrails>(this);
            Trails->SetupAttachment(Body);
            Trails->SetAbsolute(true,true,true);
            Trails->Init(static_cast<ERide>(I));
            Trails->RegisterComponent();
            break;
        }
    }
    if (MovingParts.Num() != Rotors.Num() || MovingParts.ContainsByPredicate(
        [](const TObjectPtr<UStaticMeshComponent>& Part) { return !IsValid(Part.Get()); }))
        BuildParts();
    Angles.Init(0., Rotors.Num());
    ResetTravel();
}

void AMovingVehicle::ResetTravel()
{
    if (Trails) Trails->ClearHistory();
    PreviousPosition = GetActorLocation();
    PreviousForward = GetActorForwardVector();
}

void AMovingVehicle::SetSuspension(const double (&TravelCm)[4])
{
    for (int32 I=0; I<MovingParts.Num() && I<Rotors.Num(); ++I)
    {
        const FVector& Pivot = Rotors[I].PivotCm;
        const int32 Wheel = (Pivot.X > 0. ? 0 : 2) + (Pivot.Y > 0. ? 1 : 0);
        if (IsValid(MovingParts[I]))
            MovingParts[I]->SetRelativeLocation(Pivot + FVector(0.,0.,TravelCm[Wheel]));
    }
}

void AMovingVehicle::AdvanceRotors(double ForwardMetres, double ElapsedSeconds)
{
    if (MovingParts.Num() != Rotors.Num()) return;
    if (Angles.Num() != Rotors.Num()) Angles.Init(0., Rotors.Num());
    for (int32 I = 0; I < Rotors.Num(); ++I)
    {
        const FTransportRotor& Rotor = Rotors[I];
        if (!IsValid(MovingParts[I]) || Rotor.Axis.IsNearlyZero()) continue;
        const FVector Axis = Rotor.Axis.GetSafeNormal();
        if (!bWheelsOnGround && FMath::Abs(Axis.Y) > .99) continue;
        const double Turns = Rotor.TurnsPerMetre != 0.
            ? ForwardMetres * Rotor.TurnsPerMetre
            : ElapsedSeconds * Rotor.IdleRPM * FMath::Max(0., EngineSpeedScale) / 60.;
        Angles[I] = FMath::Fmod(Angles[I] + Turns * UE_TWO_PI, UE_TWO_PI);
        FQuat Rotation(Axis, Angles[I]);
        if (Rotor.PivotCm.X > 0 && FMath::Abs(Axis.Y) > .99)
            Rotation = FQuat(FVector::UpVector, FMath::DegreesToRadians(FrontSteerDegrees)) * Rotation;
        MovingParts[I]->SetRelativeRotation(Rotation);
    }
}

void AMovingVehicle::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (CruiseSpeedKmh != 0.)
        AddActorWorldOffset(GetActorForwardVector() * (CruiseSpeedKmh * DeltaSeconds / .036));

    // Use signed displacement in the local rolling direction, ignoring lateral drift and suspension travel.
    const FVector Delta = GetActorLocation() - PreviousPosition;
    const FVector Tangent = (GetActorForwardVector() + PreviousForward).GetSafeNormal();
    const double Scale = FMath::Max(UE_DOUBLE_SMALL_NUMBER, FMath::Abs(GetActorScale3D().X));
    const double Distance = Delta.Dot(Tangent) / 100.;
    AdvanceRotors(Distance / Scale, DeltaSeconds);
    if (Trails && DeltaSeconds > 0)
    {
        if (bTravelEffects && Delta.Size() < 100. * (4. + 300. * DeltaSeconds))
            Trails->Advance(DeltaSeconds,Distance/DeltaSeconds,bWheelsOnGround,ThrottleInput,BrakeInput,FrontSteerDegrees);
        else Trails->ClearHistory();
    }
    PreviousPosition = GetActorLocation();
    PreviousForward = GetActorForwardVector();
}
