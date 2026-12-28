#include "MovingVehicle.h"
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
    if (MovingParts.Num() != Rotors.Num() || MovingParts.ContainsByPredicate(
        [](const TObjectPtr<UStaticMeshComponent>& Part) { return !IsValid(Part.Get()); }))
        BuildParts();
    Angles.Init(0., Rotors.Num());
    ResetTravel();
}

void AMovingVehicle::ResetTravel()
{
    PreviousPosition = GetActorLocation();
    PreviousForward = GetActorForwardVector();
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
    AdvanceRotors(Delta.Dot(Tangent) / (100. * Scale), DeltaSeconds);
    ResetTravel();
}
