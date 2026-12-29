#include "VehicleDynamics.h"
#include "FerryBuoyancy.h"

namespace
{
constexpr double G = 9.81;
constexpr double Straight = 300.;
constexpr double Land = -1.;
double Damping(double Rate, double Dt) { return 1. - FMath::Exp(-Rate * Dt); }
void Settle(double& Angle, double& Rate, double Target, double Frequency, double Dt)
{
    Rate += (Frequency * Frequency * (Target - Angle) - 1.55 * Frequency * Rate) * Dt;
    Angle += Rate * Dt;
}

void MovePlanar(FRideDynamics& Body, double Dt, double Response)
{
    const FVector Forward = FRotator(0, Body.Attitude.Yaw, 0).Vector();
    const FVector Right(-Forward.Y, Forward.X, 0);
    // In the turning body frame momentum initially points outside the turn.
    Body.Slip -= Body.Speed * FMath::DegreesToRadians(Body.YawRate) * Dt;
    Body.Slip *= FMath::Exp(-Response * Dt);
    Body.Position += (Forward * Body.Speed + Right * Body.Slip) * Dt;
}
}

double FRideDynamics::Length(double Radius) { return 2 * Straight + UE_TWO_PI * Radius; }

FVector FRideDynamics::Course(double Distance, double Radius, double& Yaw)
{
    const double Total = Length(Radius);
    double D = FMath::Fmod(Distance, Total);
    if (D < 0) D += Total;
    const bool bReturn = D >= Total / 2;
    if (bReturn) D -= Total / 2;
    const double Turn = FMath::Max(0., D - Straight) / Radius;
    Yaw = (bReturn ? 90. : -90.) + FMath::RadiansToDegrees(Turn);
    const double Sign = bReturn ? -1. : 1.;
    return FVector(800. - Sign * Radius * FMath::Cos(Turn),
        Sign * (Straight / 2 - FMath::Min(D,Straight) - Radius * FMath::Sin(Turn)), Land);
}

void FRideDynamics::Reset(ERide Type)
{
    *this = FRideDynamics{};
    Kind = Type;
    if (Kind == ERide::Ferry)
    {
        Position = FVector(500,7500,-3.2);
        Attitude.Yaw = -88.;
        DisplacedM3 = FFerryBuoyancy::Get().MassKg / FFerryBuoyancy::Density;
        BuoyancyN = FFerryBuoyancy::Get().MassKg * G;
        bGrounded = false;
    }
    else if (Kind == ERide::Jet)
    {
        Position = FVector(2500,7900,520);
        Attitude.Yaw = -107.5;
        Speed = 108.;
        bGrounded = false;
    }
    else
    {
        TrackDistance = 70.;
        Position = Course(TrackDistance, Kind == ERide::Train ? RailRadius : RoadRadius, Attitude.Yaw);
        Position.Z += Kind == ERide::Train ? .32 : .04;
    }
}

void FRideDynamics::Step(double Seconds, const FRideInput& Input,
                         TFunctionRef<double(FVector)> WaterSurface, double GroundZ)
{
    const double Duration = FMath::Clamp(Seconds,0.,.25);
    const int32 Steps = FMath::Max(1,FMath::CeilToInt(Duration * 90.));
    const double Dt = Duration / Steps;
    for (int32 I = 0; I < Steps; ++I)
    {
        switch (Kind)
        {
            case ERide::Ferry: Sail(Dt,Input,WaterSurface); break;
            case ERide::Jet: Fly(Dt,Input,GroundZ); break;
            default: Drive(Dt,Input); break;
        }
        Attitude.Yaw = FRotator::NormalizeAxis(Attitude.Yaw);
    }
}

void FRideDynamics::Drive(double Dt, const FRideInput& Input)
{
    const bool bRail = Kind == ERide::Train;
    const double Old = Speed;
    const double Limit = bReverse ? 8. : (bRail ? 27. : 38.);
    const double Motor = (bRail ? 1.14 : 4.8) * Input.Thrust * (bReverse ? -1 : 1);
    const double Resistance = bRail ? .032 + .0006 * Speed * Speed : .22 + .0029 * Speed * Speed;
    Speed += Motor * Dt;
    Speed = FMath::Sign(Speed) * FMath::Clamp(FMath::Abs(Speed) -
        (Resistance + Input.Brake * (bRail ? 1.55 : 9.)) * Dt, 0., Limit);
    const double Accel = (Speed - Old) / FMath::Max(Dt,1.e-8);
    if (bRail)
    {
        TrackDistance = FMath::Fmod(TrackDistance + Speed * Dt, Length(RailRadius));
        double Heading;
        const FVector Middle = Course(TrackDistance,RailRadius,Heading);
        // Orient the car along the chord between its bogies, including curve entry.
        const FVector Front = Course(TrackDistance + 6.94,RailRadius,Heading);
        const FVector Rear = Course(TrackDistance - 6.94,RailRadius,Heading);
        Position = (Front + Rear) * .5;
        Position.Z = Middle.Z + .32;
        Position = RailFrame.TransformPosition(Position);
        const double Yaw = RailFrame.TransformVector(Front - Rear).Rotation().Yaw;
        YawRate = FMath::FindDeltaAngleDegrees(Attitude.Yaw,Yaw) / FMath::Max(Dt,1.e-8);
        Attitude.Yaw = Yaw;
    }
    else
    {
        Steering += (Input.Steer * 33. / (1. + .015 * Speed * Speed) - Steering) * Damping(8.,Dt);
        const double Desired = Speed * FMath::Tan(FMath::DegreesToRadians(Steering)) / 2.226;
        const double LimitRate = 8.5 / FMath::Max(1.,FMath::Abs(Speed));
        YawRate += (FMath::RadiansToDegrees(FMath::Clamp(Desired,-LimitRate,LimitRate)) - YawRate) * Damping(9.,Dt);
        Attitude.Yaw += YawRate * Dt;
        MovePlanar(*this,Dt,10.);
    }
    Settle(Attitude.Pitch,PitchRate,Accel * (bRail ? .11 : .23),bRail ? 5. : 10.,Dt);
    Settle(Attitude.Roll,RollRate,-Speed * FMath::DegreesToRadians(YawRate) * (bRail ? .21 : .48),bRail ? 4. : 8.,Dt);
}

void FRideDynamics::Sail(double Dt, const FRideInput& Input, TFunctionRef<double(FVector)> Water)
{
    Speed += ((bReverse ? -.31 : .52) * Input.Thrust - .0038 * Speed * FMath::Abs(Speed)) * Dt;
    Speed = FMath::Sign(Speed) * FMath::Max(0., FMath::Abs(Speed) - (.017 + .65 * Input.Brake) * Dt);
    const double Turn = Input.Steer * FMath::Clamp(Speed / 5.,-1.,1.) * 5.2;
    YawRate += (Turn - YawRate) * Damping(.65,Dt);
    Attitude.Yaw += YawRate * Dt;
    MovePlanar(*this,Dt,.85);

    const auto& Hull = FFerryBuoyancy::Get();
    const FQuat Rotation = Attitude.Quaternion();
    const FDisplacement Wet = Hull.Submerged(Position, Rotation, Water);
    DisplacedM3 = Wet.Volume;
    BuoyancyN = FFerryBuoyancy::Density * G * DisplacedM3;
    const double Heave = (BuoyancyN - Hull.MassKg * G) / Hull.MassKg;
    const FVector Lever = Rotation.RotateVector(Wet.Center() - Hull.CenterOfMass);
    const FVector Bow = FRotator(0,Attitude.Yaw,0).Vector();
    const FVector Starboard(-Bow.Y,Bow.X,0);
    // Righting torque from the vertical buoyancy force about the centre of mass.
    // Estimate transverse/longitudinal inertia using radii of gyration of 15 m and 4.5 m.
    const double PitchAccel = BuoyancyN * Lever.Dot(Bow) / (Hull.MassKg * 225.);
    const double RollAccel = -BuoyancyN * Lever.Dot(Starboard) / (Hull.MassKg * 20.25);
    VerticalSpeed += (Heave - 1.6 * VerticalSpeed) * Dt;
    Position.Z += VerticalSpeed * Dt;
    PitchRate += (FMath::RadiansToDegrees(PitchAccel) - 1.65 * PitchRate) * Dt;
    RollRate += (FMath::RadiansToDegrees(RollAccel) - 1.1 * RollRate - .08 * Speed * YawRate) * Dt;
    Attitude.Pitch = FMath::Clamp(Attitude.Pitch + PitchRate * Dt,-24.,24.);
    Attitude.Roll = FMath::Clamp(Attitude.Roll + RollRate * Dt,-42.,42.);
}

void FRideDynamics::Fly(double Dt, const FRideInput& Input, double GroundZ)
{
    const bool bTaxi = bGrounded && Speed < 65.;
    Settle(Attitude.Roll,RollRate,bGrounded ? 0. : Input.Steer * 56.,2.35,Dt);
    Settle(Attitude.Pitch,PitchRate,bTaxi ? 0. : Input.Pitch * 21.,2.95,Dt);
    const double Bank = FMath::DegreesToRadians(Attitude.Roll);
    const double Pitch = FMath::DegreesToRadians(Attitude.Pitch);
    const double DesiredYaw = bGrounded ?
        (Input.Steer + Input.Rudder) * FMath::Clamp(Speed,0.,12.) :
        FMath::RadiansToDegrees(G * FMath::Tan(Bank) / FMath::Max(40.,Speed)) + 6. * Input.Rudder;
    YawRate += (DesiredYaw - YawRate) * Damping(2.5,Dt);
    Attitude.Yaw += YawRate * Dt;
    // Cruise trim offsets drag at 108 m/s. Slow flight loses lift and requires nose-up input.
    const double Thrust = Input.Thrust * 5. + (bGrounded ? 0. : .95);
    Speed = FMath::Clamp(Speed + (Thrust - Input.Brake * (bGrounded ? 7. : 4.)
        - .00008145 * Speed * Speed - (bGrounded ? .28 : G * FMath::Sin(Pitch))) * Dt,0.,260.);
    const double LiftRatio = FMath::Min(1.,FMath::Square(Speed / 73.));
    const double ClimbTarget = Speed * FMath::Sin(Pitch) * LiftRatio;
    const double AccelZ = G * (LiftRatio * FMath::Cos(Bank) - 1.) + (ClimbTarget - VerticalSpeed) * .94;
    VerticalSpeed += FMath::Clamp(AccelZ,-1.8 * G,1.4 * G) * Dt;
    MovePlanar(*this,Dt,3.);
    Position.Z += VerticalSpeed * Dt;
    bGrounded = Position.Z <= GroundZ && VerticalSpeed <= 0.;
    if (bGrounded)
    {
        Position.Z = GroundZ;
        VerticalSpeed = 0.;
    }
}
