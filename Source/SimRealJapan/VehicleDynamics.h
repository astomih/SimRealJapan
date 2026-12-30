#pragma once
#include "CoreMinimal.h"

enum class ERide : uint8 { Kei, Train, Ferry, Jet, Count };

struct FRideInput
{
    double Thrust = 0, Brake = 0, Steer = 0, Pitch = 0, Rudder = 0;
};

// World coordinates in metres, speeds in m/s, angles in UE degrees.
struct FRideDynamics
{
    ERide Kind = ERide::Kei;
    FVector Position = FVector::ZeroVector;
    FRotator Attitude = FRotator::ZeroRotator;
    double Speed = 0, VerticalSpeed = 0, Slip = 0;
    double YawRate = 0, PitchRate = 0, RollRate = 0;
    double Steering = 0, TrackDistance = 0;
    double DisplacedM3 = 0, BuoyancyN = 0;
    bool bReverse = false, bGrounded = true;
    // Metres. The generated rails and both bogies share this transform.
    FTransform RailFrame = FTransform::Identity;

    static constexpr double RailRadius = 120., RoadRadius = 140.;
    static double Length(double Radius);
    static FVector Course(double Distance, double Radius, double& Yaw);
    void Reset(ERide Type);
    void Step(double Seconds, const FRideInput& Input,
              TFunctionRef<double(FVector)> WaterSurface, double GroundZ);
private:
    void DriveTrain(double Dt, const FRideInput& Input);
    void Sail(double Dt, const FRideInput& Input, TFunctionRef<double(FVector)> WaterSurface);
    void Fly(double Dt, const FRideInput& Input, double GroundZ);
};
