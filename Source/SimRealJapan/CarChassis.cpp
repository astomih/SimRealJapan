#include "CarChassis.h"
#include "Engine/World.h"

namespace Car
{
    constexpr double MassKg = 930.;
    constexpr double HalfWheelbase = 1.113;
    constexpr double HalfTrack = .624;
    constexpr double Height = .55;
    constexpr double MaxTravel = .105;
    constexpr double SpringRate = 155.; // ばね定数 / 一輪あたりの質量 (s^-2)
    constexpr double Damping = 15.;
    constexpr double Grip = 1.05;
    const FVector Center(-.037,0.,Height);

    struct FRoad
    {
        FVector Points[4];
        double Delta[4];
        FVector Normal;

        bool Sample(const FVector& Origin, const FQuat& Rotation, UCarChassis::FGround Ground)
        {
            FVector Contacts[4];
            for (int32 I=0; I<4; ++I)
            {
                const FVector Offset(I<2 ? HalfWheelbase : -HalfWheelbase,
                    I%2 ? HalfTrack : -HalfTrack,-Height);
                Points[I] = Origin + Rotation.RotateVector(Offset);
                Contacts[I] = Points[I];
                if (!Ground(Points[I],Contacts[I].Z)) return false;
                Delta[I] = Contacts[I].Z - Points[I].Z;
            }
            const FVector Along = (Contacts[0]-Contacts[2]) + (Contacts[1]-Contacts[3]);
            const FVector Across = (Contacts[1]-Contacts[0]) + (Contacts[3]-Contacts[2]);
            Normal = (Along ^ Across).GetSafeNormal();
            return Normal.Z > .65;
        }
    };
}

UCarChassis::UCarChassis()
{
    InitBoxExtent(FVector(149.,70.,55.));
    SetMobility(EComponentMobility::Movable);
    SetCanEverAffectNavigation(false);
    SetGenerateOverlapEvents(false);
    SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
    SetCollisionResponseToAllChannels(ECR_Ignore);
    SetLinearDamping(0.f);
    SetAngularDamping(.6f);
    BodyInstance.SetMassOverride(Car::MassKg);
}

void UCarChassis::Suspend()
{
    if (!IsSimulatingPhysics()) return;
    SavedVelocity = GetPhysicsLinearVelocity();
    SavedSpin = GetPhysicsAngularVelocityInRadians();
    SetSimulatePhysics(false);
}

void UCarChassis::Park(const FRideDynamics& Ride)
{
    Suspend();
    SavedVelocity = SavedSpin = FVector::ZeroVector;
    const FQuat Rotation = Ride.Attitude.Quaternion();
    SetWorldLocationAndRotation((Ride.Position + Rotation.RotateVector(Car::Center))*100.,
        Rotation,false,nullptr,ETeleportType::TeleportPhysics);
}

void UCarChassis::ResetCar(FRideDynamics& Ride, FGround Ground)
{
    Car::FRoad Road;
    const FQuat Rotation = Ride.Attitude.Quaternion();
    if (Road.Sample(Ride.Position + Rotation.RotateVector(Car::Center),Rotation,Ground))
    {
        Ride.Attitude = FRotationMatrix::MakeFromZX(Road.Normal,Rotation.GetForwardVector()).Rotator();
        Ride.Position.Z += (Road.Delta[0]+Road.Delta[1]+Road.Delta[2]+Road.Delta[3])*.25;
    }
    for (double& Travel : TravelCm) Travel = 0.;
    Park(Ride);
}

void UCarChassis::Drive(FRideDynamics& Ride, const FRideInput& Input, double Dt, FGround Ground)
{
    const FQuat Rotation = GetComponentQuat();
    const FVector Origin = GetComponentLocation()*.01;
    Car::FRoad Road;
    if (!Road.Sample(Origin,Rotation,Ground))
    {
        // 地形未ロード時や海岸では最後に全輪の路面を取得できた姿勢に戻す。
        Ride.Speed = Ride.Slip = Ride.VerticalSpeed = 0.;
        Ride.YawRate = Ride.PitchRate = Ride.RollRate = 0.;
        Park(Ride);
        return;
    }
    if (!IsSimulatingPhysics())
    {
        SetSimulatePhysics(true);
        SetPhysicsLinearVelocity(SavedVelocity);
        SetPhysicsAngularVelocityInRadians(SavedSpin);
    }

    const FVector Velocity = GetPhysicsLinearVelocity()*.01;
    const FVector Spin = Rotation.UnrotateVector(GetPhysicsAngularVelocityInDegrees());
    Ride.Position = Origin - Rotation.RotateVector(Car::Center);
    Ride.Attitude = Rotation.Rotator();
    Ride.Speed = Velocity.Dot(Rotation.GetForwardVector());
    Ride.Slip = Velocity.Dot(Rotation.GetRightVector());
    Ride.VerticalSpeed = Velocity.Z;
    Ride.RollRate = -Spin.X;
    Ride.PitchRate = -Spin.Y;
    Ride.YawRate = Spin.Z;
    const double TargetSteer = Input.Steer*33. / (1. + .015*Ride.Speed*Ride.Speed);
    Ride.Steering += (TargetSteer-Ride.Steering)*(1.-FMath::Exp(-8.*Dt));

    const FVector Gravity(0.,0.,GetWorld()->GetGravityZ()*.01);
    const double Weight = -Gravity.Dot(Road.Normal);
    const double Direction = Ride.bReverse ? -1. : 1.;
    const double Limit = Ride.bReverse ? 8. : 38.;
    const double Motor = Direction*4.8*Input.Thrust*FMath::Clamp((Limit-Direction*Ride.Speed)/2.,0.,1.);
    const double Step = FMath::Clamp(Dt,1./120.,1./30.);
    Ride.bGrounded = false;
    for (int32 I=0; I<4; ++I)
    {
        const double Compression = Road.Delta[I]*Road.Normal.Z;
        TravelCm[I] = 100.*FMath::Clamp(Compression,-Car::MaxTravel,Car::MaxTravel);
        if (Compression < -Car::MaxTravel) continue;

        const FVector Contact = Road.Points[I] + FVector(0.,0.,Road.Delta[I]);
        const FVector PointSpeed = GetPhysicsLinearVelocityAtPoint(Contact*100.)*.01;
        const double Load = FMath::Clamp(Weight + Car::SpringRate*Compression
            - Car::Damping*PointSpeed.Dot(Road.Normal),0.,Weight*4.);
        if (Load <= 0.) continue;
        Ride.bGrounded = true;
        const FVector Heading = Rotation.RotateVector(FRotator(0.,I<2 ? Ride.Steering : 0.,0.).Vector());
        const FVector Right = (Road.Normal ^ Heading).GetSafeNormal();
        const FVector Forward = Right ^ Road.Normal;
        const double Speed = PointSpeed.Dot(Forward);
        const double Resistance = .22 + .0029*Speed*Speed + 9.*Input.Brake;
        const double Stop = -Speed/Step - Gravity.Dot(Forward) - Motor;
        const double DriveForce = Motor + FMath::Clamp(Stop,-Resistance,Resistance);
        const double Cornering = -PointSpeed.Dot(Right)*14.
            - Gravity.Dot(Right)*FMath::Clamp(1.-FMath::Abs(Speed),0.,1.);
        const FVector Tyre = (DriveForce*Forward + Cornering*Right).GetClampedToMaxSize(Load*Car::Grip);
        // Chaos は cm、ここまでは SI 単位。重力はソルバーが積分する。
        AddForceAtLocation((Load*Road.Normal + Tyre)*(Car::MassKg*.25*100.),Contact*100.);
    }
}
