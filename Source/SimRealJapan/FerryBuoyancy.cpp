#include "FerryBuoyancy.h"

namespace
{
#include "FerryHull.inl"

void Accumulate(FDisplacement& Total, FVector A, FVector B, FVector C, FVector D, double Sign = 1.)
{
    const double Volume = Sign * FMath::Abs((B-A).Dot((C-A).Cross(D-A))) / 6.;
    Total.Volume += Volume;
    Total.FirstMoment += (A+B+C+D) * (.25 * Volume);
}
}

const FFerryBuoyancy& FFerryBuoyancy::Get()
{
    static const FFerryBuoyancy Hull;
    return Hull;
}

FFerryBuoyancy::FFerryBuoyancy()
{
    Nodes.Append(Shell,UE_ARRAY_COUNT(Shell));
    const int32 Inside = Nodes.Add(FVector::ZeroVector);
    for (const auto& Face : Faces) Cells.Add(FCell{{Inside,Face[0],Face[1],Face[2]}});
    // Bisect long edges so the FFT surface can vary across the hull. Neighbouring
    // cells share the split points, keeping the interpolated water surface continuous.
    TMap<FIntPoint,int32> Edges;
    for (int32 I = 0; I < Cells.Num();)
    {
        const FCell Cell = Cells[I];
        double Longest = 7. * 7.;
        int32 A = -1, B = -1;
        for (int32 J=0; J<4; ++J)
        for (int32 K=J+1; K<4; ++K)
        {
            const double L2 = FVector::DistSquared(Nodes[Cell.V[J]],Nodes[Cell.V[K]]);
            if (L2 > Longest) { A=J; B=K; Longest=L2; }
        }
        if (A < 0) { ++I; continue; }
        const int32 U = Cell.V[A], V = Cell.V[B];
        const FIntPoint Key(FMath::Min(U,V),FMath::Max(U,V));
        int32* Mid = Edges.Find(Key);
        if (!Mid)
        {
            const FVector Point = (Nodes[U] + Nodes[V]) * .5;
            Mid = &Edges.Add(Key,Nodes.Add(Point));
        }
        Cells[I].V[A] = *Mid;
        FCell Other = Cell;
        Other.V[B] = *Mid;
        Cells.Add(Other);
    }
    const auto Design = Submerged(FVector::ZeroVector,FQuat::Identity,[](FVector) { return 0.; });
    MassKg = Design.Volume * Density;
    CenterOfMass = Design.Center();
    CenterOfMass.Z = 1.25;
}

FDisplacement FFerryBuoyancy::Submerged(FVector Origin, FQuat Rotation,
                                       TFunctionRef<double(FVector)> Surface) const
{
    // Linear signed depth within each tetrahedron. Keep the moment in the ship's
    // frame to avoid cancellation when the world origin is far away.
    TArray<double> Depth;
    Depth.Reserve(Nodes.Num());
    for (const FVector& Local : Nodes)
    {
        const FVector P = Origin + Rotation.RotateVector(Local);
        Depth.Add(Surface(P)-P.Z);
    }
    FDisplacement Total;
    auto Cut = [&](int32 A,int32 B) {
        return FMath::Lerp(Nodes[A],Nodes[B],Depth[A]/(Depth[A]-Depth[B]));
    };
    for (const FCell& Cell : Cells)
    {
        int32 V[4], Wet = 0, Dry = 4;
        for (int32 Id : Cell.V)
        {
            if (Depth[Id] > 0) V[Wet++] = Id;
            else V[--Dry] = Id;
        }
        if (!Wet) continue;
        const int32 A=V[0], B=V[1], C=V[2], D=V[3];
        if (Wet == 1)
            Accumulate(Total,Nodes[A],Cut(A,B),Cut(A,C),Cut(A,D));
        else if (Wet == 2)
        {
            // The clipped solid is a triangular prism.
            const FVector AC=Cut(A,C), AD=Cut(A,D), BC=Cut(B,C), BD=Cut(B,D);
            Accumulate(Total,Nodes[A],AC,AD,Nodes[B]);
            Accumulate(Total,Nodes[B],AC,AD,BC);
            Accumulate(Total,Nodes[B],BC,AD,BD);
        }
        else
        {
            Accumulate(Total,Nodes[A],Nodes[B],Nodes[C],Nodes[D]);
            if (Wet == 3) Accumulate(Total,Nodes[D],Cut(D,A),Cut(D,B),Cut(D,C),-1.);
        }
    }
    return Total;
}
