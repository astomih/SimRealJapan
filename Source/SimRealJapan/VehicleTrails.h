#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "VehicleDynamics.h"
#include "VehicleTrails.generated.h"

class AWaterActor;
class UTextureRenderTarget2D;

/** World-space trails. All simulation distances are in metres. */
UCLASS()
class UVehicleTrails : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    void Init(ERide Type);
    void Advance(double Dt, double Speed, bool Grounded, double Thrust, double Brake, double Steering);
    void ClearHistory();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    bool HasWake() const { return Wake && !Foam.IsEmpty(); }

private:
    struct FPuff
    {
        FVector P, V;
        FLinearColor Color;
        double R, Life, Angle, Age = 0;
        bool Spark = false;
    };
    struct FStrip
    {
        FVector A,B,HalfWidth;
        FLinearColor Color;
        double Life, Age = 0;
    };
    struct FFoam
    {
        FVector2D P, V;
        double Radius, Gain, Life, Age = 0;
    };

    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Wake;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Plume;
    TWeakObjectPtr<AWaterActor> Ocean;
    TWeakObjectPtr<UMaterialInstanceDynamic> BoundWater;
    TArray<FPuff> Puffs;
    TArray<FStrip> Strips;
    TArray<FFoam> Foam;
    TArray<FVector> Contact;
    FRandomStream Random{3631};
    ERide Kind = ERide::Kei;
    FVector Last = FVector::ZeroVector;
    FQuat LastRotation = FQuat::Identity;
    double SpawnTime = 0, WakeTime = 0, WakeDistance = 0;
    bool Started = false;
    void UpdateWake(double Dt, FVector P, FQuat Rotation, double Speed);
    void DrawWake(FVector P, FQuat Rotation, double Speed);
    void DetachWake();
    void RenderTrails();
};
