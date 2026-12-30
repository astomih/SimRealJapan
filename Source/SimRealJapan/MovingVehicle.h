#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MovingVehicle.generated.h"

USTRUCT(BlueprintType)
struct FTransportRotor
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rotor")
    TObjectPtr<UStaticMesh> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rotor")
    FVector PivotCm = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rotor")
    FVector Axis = FVector::RightVector;

    /** Signed turns per metre of forward travel. Zero selects independent RPM. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rotor")
    double TurnsPerMetre = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Rotor")
    double IdleRPM = 0;
};

/** Kinematic visuals. Move along local +X or let a route controller move this actor. */
UCLASS(Blueprintable)
class SIMREALJAPAN_API AMovingVehicle : public AActor
{
    GENERATED_BODY()
public:
    AMovingVehicle();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Transport")
    TObjectPtr<UStaticMeshComponent> Body;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Transport")
    TObjectPtr<UStaticMesh> BodyMesh;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Transport")
    TArray<FTransportRotor> Rotors;

    /** Free straight-line preview. Leave at zero if movement comes from a controller or Sequencer. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion", meta=(DisplayName="Cruise Speed (km/h)"))
    double CruiseSpeedKmh = 0;

    /** Steering around the local vertical axis, applied to the front wheels. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion")
    double FrontSteerDegrees = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effects")
    bool bTravelEffects = true;

    UPROPERTY(Transient)
    TObjectPtr<class UVehicleTrails> Trails;
    double ThrottleInput = 0, BrakeInput = 0;

    /** Set false when airborne. Affects wheels only, not fans or screws. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion")
    bool bWheelsOnGround = true;

    /** Multiplier for independently spinning engine fans and radar. Set to zero to stop them. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Motion", meta=(ClampMin="0"))
    double EngineSpeedScale = 1;

    /** Reset distance tracking after a teleport or route change. */
    UFUNCTION(BlueprintCallable, Category="Motion")
    void ResetTravel();
    void SetSuspension(const double (&TravelCm)[4]);

    /** Advance only the moving parts. Can also be used to animate a stationary display. */
    UFUNCTION(BlueprintCallable, Category="Motion")
    void AdvanceRotors(double ForwardMetres, double ElapsedSeconds);

private:
    UPROPERTY()
    TArray<TObjectPtr<UStaticMeshComponent>> MovingParts;

    TArray<double> Angles;
    FVector PreviousPosition = FVector::ZeroVector;
    FVector PreviousForward = FVector::ForwardVector;
    void BuildParts();
};
