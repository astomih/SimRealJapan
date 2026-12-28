#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "VehicleDynamics.h"
#include "MovingVehicle.h"
#include "RideGameMode.generated.h"

class AWaterActor;
class ACameraActor;

UCLASS()
class SIMREALJAPAN_API ARideGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARideGameMode();
};

UCLASS()
class SIMREALJAPAN_API ARideController : public APlayerController
{
    GENERATED_BODY()
public:
    virtual void PostProcessInput(float DeltaTime, bool bGamePaused) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Select(ERide Type);
    void Leave();
    const FRideDynamics& State() const { return Ride; }
    bool IsSelecting() const { return bMenu; }
    bool IsDriving() const { return IsValid(Vehicle); }
    int32 Highlight() const { return Selection; }

private:
    UPROPERTY(Transient) TObjectPtr<AMovingVehicle> Vehicle;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> ChaseCamera;
    UPROPERTY(Transient) TObjectPtr<AActor> Track;
    TWeakObjectPtr<AWaterActor> Water;
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    FRideDynamics Ride;
    bool bMenu = false, bStickHeld = false;
    int32 Selection = 0;
    double Orbit = 0, Elevation = 0;
    void ToggleMenu();
    void SetFreeInput(bool bFree);
    void ResetRide();
    void Simulate(float Dt, const FRideInput& Input);
    void Follow();
    void CreateTrack();
    bool OnLand(FVector Position) const;
};

UCLASS()
class SIMREALJAPAN_API ARideHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    virtual void BeginPlay() override;
private:
    UPROPERTY(Transient) TArray<TObjectPtr<UTexture2D>> Pictures;
};
