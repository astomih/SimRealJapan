#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "VehicleDynamics.h"
#include "MovingVehicle.h"
#include "RideGameMode.generated.h"

class AWaterActor;
class UCarChassis;
enum class ECarView : uint8 { Chase, Driver, Hood, Bumper, Count };
class ACameraActor;
class UJapanNavigator;

struct FRideStart
{
    FVector Point = FVector::ZeroVector;
    double Yaw = -90., Clearance = 0.;
};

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
    ARideController();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Japan")
    TObjectPtr<UJapanNavigator> Navigator;
    UFUNCTION(Exec) void GoToCity(const FString& Prefecture, const FString& Municipality);
    UFUNCTION(Exec) void TokyoStation();
    UFUNCTION(Exec) void TokyoTestCourse();
    virtual void PostProcessInput(float DeltaTime, bool bGamePaused) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool Select(ERide Type);
    void Leave();
    const FRideDynamics& State() const { return Ride; }
    ECarView CameraView() const { return CarView; }
    bool WeatherOpen() const { return bWeatherOpen; }
    int32 WeatherPage=0, WeatherRow=0;
    bool IsSelecting() const { return bMenu; }
    bool IsDriving() const { return IsValid(Vehicle); }
    int32 Highlight() const { return Selection; }
    bool IsPlacing() const { return MapCamera != nullptr; }
    const FRideStart& Marker() const { return Cursor; }
    const FString& PlacementError() const { return StartError; }
    FVector MarkerLLH() const;
    double MapHeight() const { return Zoom; }
    bool CustomStart() const { return bCustomStart; }

private:
    UPROPERTY(Transient) TObjectPtr<AMovingVehicle> Vehicle;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> ChaseCamera;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> MapCamera;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> OriginalWater;
    FVector WaterHome = FVector::ZeroVector;
    EComponentMobility::Type WaterMobility = EComponentMobility::Static;
    FRideStart Cursor, Departure;
    double Zoom = 500.;
    bool bCustomStart = false;
    FString StartError;
    void FindSurfaces();
    void BeginPlacement();
    void EndPlacement();
    void UpdatePlacement(float Dt);
    void CheckPlacement();
    bool StartRide(ERide Type, const FRideStart* Start);
    void RestoreWater();
    void PlaceWater(UMaterialInterface* Material);
    UPROPERTY(Transient) TObjectPtr<AActor> Track;
    TWeakObjectPtr<AWaterActor> Water;
    TWeakObjectPtr<UStaticMeshComponent> Terrain;
    FRideDynamics Ride;
    UPROPERTY(Transient) TObjectPtr<UCarChassis> Chassis;
    ECarView CarView = ECarView::Chase;
    bool RoadAt(const FVector& Point, double& Height) const;
    bool bMenu = false, bStickHeld = false;
    double ListRepeat = 0.;
    int32 ListDirection = 0;
    int32 Selection = 0;
    double Orbit = 0, Elevation = 0;
    bool bWeatherOpen=false;
    bool HandleWeatherInput(float DeltaTime);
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
