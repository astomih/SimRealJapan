#include "VehicleTrails.h"
#include "LiveWeatherSubsystem.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

void UVehicleTrails::Init(ERide Type)
{
    Kind = Type;
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCastShadow(false);
    SetCanEverAffectNavigation(false);
    auto* Base = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Vehicles/FX/M_RidePlume.M_RidePlume"));
    if (Base) Plume = CreateDynamicMaterialInstance(0,Base);
}

void UVehicleTrails::ClearHistory()
{
    DetachWake();
    Puffs.Reset();
    Strips.Reset();
    Foam.Reset();
    Started = false;
    SpawnTime = WakeTime = WakeDistance = 0;
    if (GetNumSections()) ClearAllMeshSections();
}

void UVehicleTrails::EndPlay(const EEndPlayReason::Type Reason)
{
    DetachWake();
    Super::EndPlay(Reason);
}

void UVehicleTrails::Advance(double Dt, double Speed, bool Grounded, double Thrust, double Brake, double Steering)
{
    Dt = FMath::Min(Dt,.25);
    const FVector P = GetOwner()->GetActorLocation()*.01;
    const FQuat Q = GetOwner()->GetActorQuat();
    const double V = FMath::Abs(Speed);
    if (!Started)
    {
        Last = P;
        LastRotation = Q;
        SetWorldLocation(P*100.);
        Started = true;
    }
    if (Kind == ERide::Ferry) UpdateWake(Dt,P,Q,Speed);
    if (!Plume) return;
    if (V < .12 && Puffs.IsEmpty() && Strips.IsEmpty())
    {
        Last = P;
        LastRotation = Q;
        return;
    }
    FVector Wind = FVector::ZeroVector;
    bool Day = true;
    if (auto* Live = GetWorld()->GetSubsystem<ULiveWeatherSubsystem>(); Live && Live->Weather.bValid)
    {
        const double A = FMath::DegreesToRadians(Live->Weather.WindFromDegrees);
        Wind = FVector(-FMath::Sin(A),FMath::Cos(A),0)*Live->Weather.WindSpeedMS;
        Day = Live->Weather.bIsDay;
    }
    Plume->SetScalarParameterValue(TEXT("Brightness"),Day ? 1.8f : .12f);
    for (FPuff& F : Puffs)
    {
        F.Age += Dt;
        if (F.Spark) F.V.Z -= 9.81 * Dt;
        else F.V += (Wind - FVector(F.V.X,F.V.Y,0)) * (1.-FMath::Exp(-.68*Dt));
        F.P += F.V*Dt;
    }
    Puffs.RemoveAllSwap([](const FPuff& F){ return F.Age >= F.Life; });
    for (FStrip& S : Strips) S.Age += Dt;
    Strips.RemoveAll([](const FStrip& S){ return S.Age >= S.Life; });

    // Emit on a time grid and interpolate along the travelled segment, including at low FPS.
    // Keep adjacent condensation plumes overlapping even at maximum airspeed.
    const double Step = Kind == ERide::Jet && !Grounded ? FMath::Clamp(.6/FMath::Max(1.,V),1./420.,1./36.) : 1./36.;
    SpawnTime += Dt;
    const double Scale = FMath::Abs(GetOwner()->GetActorScale3D().X);
    const FVector Forward = Q.GetForwardVector();
    const FVector Right = Q.GetRightVector();
    auto Puff = [&](FVector Where,FVector Velocity,FLinearColor Tint,double Radius,double Life,bool Spark=false)
    {
        const FVector Jitter = Random.VRand() * (.26 * Radius);
        Puffs.Add({Where+Jitter,Velocity+Jitter,Tint,Radius*Random.FRandRange(.82f,1.22f),
                   Life*Random.FRandRange(.83f,1.14f),Random.FRandRange(0.f,UE_TWO_PI),0.,Spark});
    };
    if (V < .12) SpawnTime = 0.;
    while (SpawnTime >= Step)
    {
        SpawnTime -= Step;
        const double T = FMath::Clamp(1.-SpawnTime/Dt,0.,1.);
        const FVector At = FMath::Lerp(Last,P,T);
        const FQuat Turn = FQuat::Slerp(LastRotation,Q,T);
        auto Local = [&](double X,double Y,double Z) { return At + Turn.RotateVector(FVector(X,Y,Z)*Scale); };
        const float Load = FMath::Clamp(V/12.,.04,1.);
        if (Kind == ERide::Kei)
        {
            Puff(Local(-1.76,.43,.24),-Forward*.87+FVector(0,0,.31),
                FLinearColor(.46,.48,.51,.045+.068*Thrust),.14,.76);
        }
        for (double Sign : {-1.,1.})
        {
            const FVector Out = Right * Sign;
            switch (Kind)
            {
            case ERide::Kei:
            {
                const double Skid = FMath::Clamp(Brake + V*V*FMath::Abs(Steering)*.0009,0.,1.);
                if (V > 1.2)
                    Puff(Local(-1.19,Sign*.65,.11),Out*.44+FVector(0,0,.57),
                        FLinearColor(.45,.39,.32,Load*(.068+.17*Skid)),.19+.1*Skid,.82);
                break;
            }
            case ERide::Train:
            {
                const float Fast = FMath::Clamp(V/8.,0.,1.);
                const FVector Rail = Local(Speed >= 0 ? -7.97 : 7.97,Sign*.86,.08);
                Puff(Rail,Out*.78+FVector(0,0,.45),FLinearColor(.42,.36,.29,.018+.115*Fast),.27,1.42);
                if (V>2. && Brake>.35)
                    for (int32 J=0; J<2; ++J)
                        Puff(Rail,-Forward*Speed*.26+Out*Random.FRandRange(0.f,2.f)+FVector(0,0,Random.FRandRange(1.f,3.f)),
                             FLinearColor(1,.44,.075,.95),.065,.28,true);
                break;
            }
            case ERide::Ferry:
            {
                const float Fast = FMath::Clamp(V/5.,0.,1.);
                Puff(Local(-5.37,Sign*.68,14.37),FVector(0,0,2.4)-Forward*.59,
                     FLinearColor(.071,.084,.092,(.04+.13*Thrust)*FMath::Min(1.,V)),.82,4.);
                if (Contact.Num() && V > .42)
                {
                    const FVector Hit = Contact[Random.RandRange(0,Contact.Num()-1)];
                    const FVector Side = Right * FMath::Sign((Hit-P).Dot(Right));
                    Puff(Hit,Side*(.48+Fast)+FVector(0,0,.3+Fast*.84),
                        FLinearColor(.72,.87,.96,.39*Fast),.27+Fast*.38,.74);
                }
                break;
            }
            case ERide::Jet:
                if (!Grounded && V > 55.)
                {
                    const double Power = FMath::Clamp((V-55.)/65.,0.,1.);
                    Puff(Local(1.6,Sign*5.734,1.86),-Forward*12.,
                         FLinearColor(.55,.62,.68,.022*Power),1.26,1.08);
                    Puff(Local(-5.62,Sign*17.12,4.43),Out*.37-FVector(0,0,.54),
                         FLinearColor(.8,.92,1.,.132*Power),.68,1.67);
                }
                else if (Grounded && V>8. && Brake>.2)
                    Puff(Local(-1.85,Sign*3.5,.13),Out*.65+FVector(0,0,1.2),FLinearColor(.53,.55,.57,.32),.62,1.33);
                break;
            default: break;
            }
        }
    }
    if (V > .6 && !P.Equals(Last,.001))
    {
        for (double Sign : {-1.,1.})
        {
            auto Mark = [&](FVector Offset,double Width,FLinearColor Color,double Life,bool Flat)
            {
                FVector A = Last+LastRotation.RotateVector(Offset*Scale);
                FVector B = P+Q.RotateVector(Offset*Scale);
                if (Flat) { A.Z = Last.Z+.012; B.Z = P.Z+.012; }
                Strips.Add({A,B,Right*Width*Scale,Color,Life});
            };
            if (Kind == ERide::Kei && Grounded)
            {
                const double GripLoss = FMath::Clamp(Brake + V*V*FMath::Abs(Steering)*.0009,0.,1.);
                Mark(FVector(-1.15,.624*Sign,0),.092,FLinearColor(.006,.006,.007,.12+.72*GripLoss),4.,true);
            }
            if (Kind == ERide::Jet && !Grounded && V>55.)
            {
                const double Load = FMath::Clamp((V-55.)/65.+FMath::Abs(Right.Z)*.6,0.,1.);
                Mark(FVector(-5.62,Sign*17.12,4.43),.21,FLinearColor(.74,.89,1.,.28*Load),.92,false);
            }
        }
    }
    Last = P;
    LastRotation = Q;
    RenderTrails();
}

void UVehicleTrails::RenderTrails()
{
    const int32 Count = Strips.Num()+Puffs.Num();
    if (!Count)
    {
        if (GetNumSections()) ClearAllMeshSections();
        return;
    }
    const auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || !PC->PlayerCameraManager) return;
    const FQuat Camera = PC->PlayerCameraManager->GetCameraRotation().Quaternion();
    if (FVector::DistSquared(Last,GetComponentLocation()*.01)>1000.*1000.) SetWorldLocation(Last*100.);
    const FVector Origin = GetComponentLocation()*.01;
    const int32 Capacity = ((Count+127)/128)*128;
    TArray<FVector> Verts;
    TArray<FVector2D> UV;
    TArray<FColor> Tint;
    Verts.Reserve(Capacity*4);
    UV.Reserve(Capacity*4);
    Tint.Reserve(Capacity*4);
    auto Quad = [&](FVector A,FVector B,FVector Width,FLinearColor Color,double Gain,double Mode)
    {
        for (int32 J=0; J<4; ++J)
        {
            const bool Positive = J==1 || J==2;
            Verts.Add(((J<2 ? A : B) - Origin + (Positive ? Width : -Width))*100.);
            UV.Emplace(Mode+(Positive ? .9999 : 0.),J<2 ? 0. : 1.);
            FLinearColor C = Color;
            C.A *= Gain;
            Tint.Add(C.ToFColor(false));
        }
    };
    for (const FStrip& S : Strips)
    {
        const double T = S.Age/S.Life;
        Quad(S.A,S.B,S.HalfWidth*(1.+T),S.Color,1.-T,2.);
    }
    for (const FPuff& F : Puffs)
    {
        const double T = F.Age/F.Life;
        const double Angle = F.Angle + T*.71;
        const double R = F.R * (F.Spark ? 1. : 1.+2.4*T);
        const FVector H = F.Spark ? F.V*.023 : Camera.RotateVector(FVector(0,-FMath::Sin(Angle),FMath::Cos(Angle)))*R;
        const FVector W = F.Spark ? Camera.GetRightVector()*R : Camera.RotateVector(FVector(0,FMath::Cos(Angle),FMath::Sin(Angle)))*R;
        Quad(F.P-H,F.P+H,W,F.Color,FMath::Square(1.-T),F.Spark ? 4. : 0.);
    }
    // Keep the index buffer and scene proxy while the particle count changes.
    Verts.AddZeroed((Capacity-Count)*4);
    UV.AddZeroed((Capacity-Count)*4);
    Tint.AddZeroed((Capacity-Count)*4);
    const FProcMeshSection* Section = GetProcMeshSection(0);
    if (Section && Section->ProcVertexBuffer.Num()==Verts.Num())
        UpdateMeshSection(0,Verts,{},UV,Tint,{});
    else
    {
        TArray<int32> Indices;
        Indices.Reserve(Capacity*6);
        for (int32 I=0; I<Verts.Num(); I+=4) Indices.Append({I,I+1,I+2,I,I+2,I+3});
        CreateMeshSection(0,Verts,Indices,{},UV,Tint,{},false);
    }
}
