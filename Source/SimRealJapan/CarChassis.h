#pragma once

#include "CoreMinimal.h"
#include "Components/BoxComponent.h"
#include "VehicleDynamics.h"
#include "CarChassis.generated.h"

// 車体の剛体は描画メッシュから独立させ、四輪で地形をサンプリングする。
UCLASS()
class UCarChassis : public UBoxComponent
{
    GENERATED_BODY()
public:
    using FGround = TFunctionRef<bool(const FVector&, double&)>;
    UCarChassis();
    void ResetCar(FRideDynamics& Ride, FGround Ground);
    void Drive(FRideDynamics& Ride, const FRideInput& Input, double Dt, FGround Ground);
    void Suspend();
    double TravelCm[4] = {};

private:
    FVector SavedVelocity = FVector::ZeroVector;
    FVector SavedSpin = FVector::ZeroVector;
    void Park(const FRideDynamics& Ride);
};
