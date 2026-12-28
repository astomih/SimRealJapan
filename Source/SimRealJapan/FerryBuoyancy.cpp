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

void FFerryBuoyancy::Waterline(FVector Origin, FQuat Rotation, TFunctionRef<double(FVector)> Surface,
                              TArray<FVector>& Points) const
{
    Points.Reset();
    // Clip each exterior face, not the internal tetrahedral partition. Split long
    // triangles to follow the FFT crests between the bow and stern.
    auto Slice = [&](auto& Self, FVector A, FVector B, FVector C) -> void
    {
        const double AB = FVector::DistSquared(A,B), BC = FVector::DistSquared(B,C), CA = FVector::DistSquared(C,A);
        if (FMath::Max3(AB,BC,CA) > 16.)
        {
            if (BC >= AB && BC >= CA) Swap(A,C);
            else if (CA >= AB) Swap(B,C);
            const FVector Mid = (A+B)*.5;
            Self(Self,A,Mid,C);
            Self(Self,Mid,B,C);
            return;
        }
        const FVector P[] = {A,B,C};
        const double D[] = {A.Z-Surface(A), B.Z-Surface(B), C.Z-Surface(C)};
        FVector Ends[2];
        int32 Count = 0;
        for (int32 I=0; I<3; ++I)
        {
            const int32 J = (I+1)%3;
            if ((D[I] > 0) != (D[J] > 0))
                Ends[Count++] = FMath::Lerp(P[I],P[J],D[I]/(D[I]-D[J]));
        }
        if (Count != 2) return;
        const double Length = FVector::Distance(Ends[0],Ends[1]);
        const int32 Steps = FMath::CeilToInt(Length/.36);
        for (int32 I=0; I<Steps; ++I)
            Points.Add(FMath::Lerp(Ends[0],Ends[1],(I+.5)/Steps));
    };
    FVector World[UE_ARRAY_COUNT(Shell)];
    for (int32 I=0; I<UE_ARRAY_COUNT(Shell); ++I)
        World[I] = Origin + Rotation.RotateVector(Shell[I]);
    for (const auto& Face : Faces)
        Slice(Slice,World[Face[0]],World[Face[1]],World[Face[2]]);
}
