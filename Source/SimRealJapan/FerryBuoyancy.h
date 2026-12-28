#pragma once
#include "CoreMinimal.h"

struct FDisplacement
{
    double Volume = 0;
    FVector FirstMoment = FVector::ZeroVector;
    FVector Center() const { return Volume > 1.e-9 ? FirstMoment / Volume : FVector::ZeroVector; }
};

// Convex shell partitioned into tetrahedra. All distances are in metres.
class FFerryBuoyancy
{
public:
    static const FFerryBuoyancy& Get();
    static constexpr double Density = 1025.; // seawater, kg/m^3
    double MassKg = 0;
    FVector CenterOfMass = FVector::ZeroVector;
    FDisplacement Submerged(FVector Origin, FQuat Rotation, TFunctionRef<double(FVector)> Surface) const;
    // Sample the actual hull/sea intersection in world metres.
    void Waterline(FVector Origin, FQuat Rotation, TFunctionRef<double(FVector)> Surface,
                   TArray<FVector>& Points) const;
private:
    FFerryBuoyancy();
    struct FCell { int32 V[4]; };
    TArray<FVector> Nodes;
    TArray<FCell> Cells;
};
