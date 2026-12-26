#include "OceanFFTCalculator.h"
#include "HAL/IConsoleManager.h"
#include "OceanFFTCalculator.ispc.generated.h"

#include "DrawDebugHelpers.h"
#include "../../../../../Shaders/OceanJonswap.ush"

static TAutoConsoleVariable<int32> CVarShowOceanDisplacement(
	TEXT("ocean.ShowDisplacement"),
	0,
	TEXT("If true, will show the displacement calculated on the CPU"),
	ECVF_Default);

FVector4 FOceanFFTCalculator::Initialize(float Hs, float Tp, float Gamma, float FromDegrees)
{
    static_assert(GRID_SIZE == 64 && NUM_CASCADES == 4);
    const float Peak = 2.f * PI / Tp;
    const float Bearing = FMath::DegreesToRadians(FromDegrees);
    double Power = 0.0;
    for (int32 Band = 0; Band < NUM_CASCADES; ++Band)
    for (int32 Y = 0; Y < GRID_SIZE; ++Y)
    for (int32 X = 0; X < GRID_SIZE; ++X)
    {
        const int32 I = GetIndex(X,Y,Band);
        const int32 Kx = X - GRID_SIZE/2, Ky = Y - GRID_SIZE/2;
        const float Mode = OceanMode(Kx, Ky, Band, OceanData.PatchLength[Band],
                                     OceanData.Gravity, Peak, Gamma, Bearing);
        Power += double(Mode) * Mode;
        float Sin, Cos;
        FMath::SinCos(&Sin, &Cos, OceanPhase(Kx,Ky,Band));
        const float Pos = FMath::Max(Mode, 0.f);
        const float Neg = FMath::Max(-Mode, 0.f);
        OceanData.SpectrumGridX[I] = Pos * Cos;
        OceanData.SpectrumGridY[I] = Pos * Sin;
        OceanData.SpectrumGridZ[I] = Neg * Cos;
        OceanData.SpectrumGridW[I] = Neg * Sin;
    }

    // Parseval: both FFT passes divide by N. Target combined variance = (Hs/4)^2.
    const float Scale = Power > 0 ? (Hs * 0.25 * GRID_SIZE * GRID_SIZE) / FMath::Sqrt(Power) : 0.f;
    for (int32 I = 0; I < GRID_SIZE * GRID_SIZE * NUM_CASCADES; ++I)
    {
        OceanData.SpectrumGridX[I] *= Scale;
        OceanData.SpectrumGridY[I] *= Scale;
        OceanData.SpectrumGridZ[I] *= Scale;
        OceanData.SpectrumGridW[I] *= Scale;
    }
    CalculatedEngineTime = -1.f;
    return FVector4(Scale, Peak, Gamma, Bearing);
}

void FOceanFFTCalculator::Calculate(UWorld* World)
{
    // don't do anything if it was already calculated this frame
    if (CalculatedEngineTime >= World->TimeSeconds) return;

    OCEAN_SCOPE_CYCLE_COUNTER(OceanCalculate);

    float AnimationTime = FMath::Fmod(World->TimeSeconds, OceanData.RepeatPeriod);

    CalculateGridTimeStep(AnimationTime);
    CalculateRowPasses();
    CalculateColPasses();

    CalculatedEngineTime = World->TimeSeconds;
}

void FOceanFFTCalculator::CalculateGridTimeStep(float AnimationTime)
{
    OCEAN_SCOPE_CYCLE_COUNTER(VectorTimeStep);

	ParallelFor(BATCH_COUNT, [&](int32 BatchIndex)
    {
        int32 StartX = BatchIndex * BatchSize;

        ispc::FOceanFFTCalculator_TimeStepRow(
            StartX,
            StartX + BatchSize,
            AnimationTime,
            (ispc::FOceanFFTData&)OceanData
        );
    });
}

void FOceanFFTCalculator::CalculateRowPasses()
{
    ParallelFor(BATCH_COUNT, [&](int32 BatchIndex)
    {
        // each task needs it own ping pong array
        float PingPongArrayX[GRID_SIZE * PING_PONG_SLOTS];
        float PingPongArrayY[GRID_SIZE * PING_PONG_SLOTS];
        float PingPongArrayZ[GRID_SIZE * PING_PONG_SLOTS];

        int32 StartY = BatchIndex * BatchSize;
        for(int Y = StartY; Y < StartY + BatchSize; Y++)
        {
            for(int32 CascadeIndex = 0; CascadeIndex < OceanData.NumCascades; CascadeIndex++)
            {
                CalculateRowPass(Y, CascadeIndex, PingPongArrayX, PingPongArrayY, PingPongArrayZ);
            }
        }
    });
}

void FOceanFFTCalculator::CalculateRowPass(
    int32 Y,
    int32 CascadeIndex,
    float* PingPongArrayX,
    float* PingPongArrayY,
    float* PingPongArrayZ
    )
{
    OCEAN_SCOPE_CYCLE_COUNTER(VectorRowPass);

    ispc::FOceanFFTCalculator_RowPass(
        Y,
        CascadeIndex,
        (ispc::FOceanFFTData&)OceanData,
        PingPongArrayX,
        PingPongArrayY,
        PingPongArrayZ
    );
}

void FOceanFFTCalculator::CalculateColPasses()
{
    ParallelFor(BATCH_COUNT, [&](int32 BatchIndex)
    {
        float PingPongArrayX[GRID_SIZE * PING_PONG_SLOTS];
        float PingPongArrayY[GRID_SIZE * PING_PONG_SLOTS];
        float PingPongArrayZ[GRID_SIZE * PING_PONG_SLOTS];

        int32 StartY = BatchIndex * BatchSize;
        for(int Y = StartY; Y < StartY + BatchSize; Y++)
        {
            for(int32 CascadeIndex = 0; CascadeIndex < OceanData.NumCascades; CascadeIndex++)
            {
                CalculateColPass(Y, CascadeIndex, PingPongArrayX, PingPongArrayY, PingPongArrayZ);
            }
        }
    });
}

void FOceanFFTCalculator::CalculateColPass(
    int32 Y,
    int32 CascadeIndex,
    float* PingPongArrayX,
    float* PingPongArrayY,
    float* PingPongArrayZ)
{
    OCEAN_SCOPE_CYCLE_COUNTER(VectorColPass);

    ispc::FOceanFFTCalculator_ColPass(
        Y,
        CascadeIndex,
        (ispc::FOceanFFTData&)OceanData,
        PingPongArrayX,
        PingPongArrayY,
        PingPongArrayZ
    );
}

void FOceanFFTCalculator::ShowDebugDisplacementPoints(UWorld* World, const FVector& CharacterLocation)
{
    if (CVarShowOceanDisplacement.GetValueOnGameThread())
    {
        OCEAN_SCOPE_CYCLE_COUNTER(OceanShowDebugDisplacementPoints);

        // get location to nearest meter and use that as the center of the points
        FVector Location = FVector(
            FMath::RoundHalfFromZero(CharacterLocation.X * DebugGridCellSize) / DebugGridCellSize,
            FMath::RoundHalfFromZero(CharacterLocation.Y * DebugGridCellSize) / DebugGridCellSize,
            0
        );

        const float DebugGridHalfSize = DebugGridSize / 2.f;

        for (int Y = 0; Y < DebugGridSize; Y++)
        {
            for (int X = 0; X < DebugGridSize; X++)
            {
                FVector GridPointLocation = FVector(
                    Location.X + ((X - DebugGridHalfSize) * DebugGridCellSize),
                    Location.Y + ((Y - DebugGridHalfSize) * DebugGridCellSize),
                    0.f
                );

                FVector Displacement = GetDisplacementAtPoint(GridPointLocation);
                FColor Color = FColor(0.f, 255.f, 0.f, 255.f);

                if (X == DebugGridHalfSize && Y == DebugGridHalfSize)
                    Color = FColor(255.f, 0.f, 0.f, 255.f);

                DrawDebugPoint(World, GridPointLocation + Displacement, 5.f, Color, false, 0.f, 0);

                if ((X - DebugGridHalfSize) >= -3 && (X - DebugGridHalfSize) <= 3 &&
                    (Y - DebugGridHalfSize) >= -3 && (Y - DebugGridHalfSize) <= 3)
                {
                    DrawDebugString(World, GridPointLocation, LexToString(Displacement.Z), nullptr, Color, 0.f);
                }
            }
        }
    }
}

FVector FOceanFFTCalculator::GetCascadeValue(FVector PointLocation, int32 CascadeIndex)
{
    float U = FMath::Frac(PointLocation.X / OceanData.PatchLength[CascadeIndex] / CentimetersPerMeter);
    float V = FMath::Frac(PointLocation.Y / OceanData.PatchLength[CascadeIndex] / CentimetersPerMeter);
    FIntVector4 Indexes = GetBoundingArrayIndexesFromUV(U, V, OceanData.GridSize, true);

    int32 Index00 = GetIndex(Indexes.X, Indexes.Y, CascadeIndex);
    int32 Index01 = GetIndex(Indexes.X, Indexes.W, CascadeIndex);
    int32 Index10 = GetIndex(Indexes.Z, Indexes.Y, CascadeIndex);
    int32 Index11 = GetIndex(Indexes.Z, Indexes.W, CascadeIndex);

    return BilinearInterpolation(
        U,
        V,
        FVector(OceanData.DisplacementGridX[Index00], OceanData.DisplacementGridY[Index00], OceanData.DisplacementGridZ[Index00]), // Value00
        FVector(OceanData.DisplacementGridX[Index01], OceanData.DisplacementGridY[Index01], OceanData.DisplacementGridZ[Index01]), // Value01
        FVector(OceanData.DisplacementGridX[Index10], OceanData.DisplacementGridY[Index10], OceanData.DisplacementGridZ[Index10]), // Value10
        FVector(OceanData.DisplacementGridX[Index11], OceanData.DisplacementGridY[Index11], OceanData.DisplacementGridZ[Index11]), // Value11
        OceanData.GridSize
    );
}

FVector FOceanFFTCalculator::GetDisplacementAtPoint(FVector PointLocation)
{
    FVector Displacement = GetCascadeValue(PointLocation, 0);
    Displacement += GetCascadeValue(PointLocation, 1);
    Displacement += GetCascadeValue(PointLocation, 2);
    Displacement += GetCascadeValue(PointLocation, 3);
    return Displacement;
}

FIntVector4 FOceanFFTCalculator::GetBoundingArrayIndexesFromUV(float U, float V, int32 ArraySize, bool bWrap)
{
    const float X = U * (float)(ArraySize) - 0.5f;
    const float Y = V * (float)(ArraySize) - 0.5f;

    int32 X1 = FMath::Floor(X);
    int32 X2 = FMath::Floor(X + 1);
    int32 Y1 = FMath::Floor(Y);
    int32 Y2 = FMath::Floor(Y + 1);

    if (bWrap)
    {
        X1 = WrapIndex(X1, ArraySize);
        X2 = WrapIndex(X2, ArraySize);
        Y1 = WrapIndex(Y1, ArraySize);
        Y2 = WrapIndex(Y2, ArraySize);
        return FIntVector4(X1, Y1, X2, Y2);
    }
    else
    {
        X1 = ClampIndex(X1, ArraySize);
        X2 = ClampIndex(X2, ArraySize);
        Y1 = ClampIndex(Y1, ArraySize);
        Y2 = ClampIndex(Y2, ArraySize);
        return FIntVector4(X1, Y1, X2, Y2);
    }
}

int32 FOceanFFTCalculator::WrapIndex(const int32 Index, const int32 ArraySize)
{
    if (Index < 0)
        return ArraySize - 1;

    if (Index >= ArraySize)
        return 0;

    return Index;
}

int32 FOceanFFTCalculator::ClampIndex(const int32 Index, const int32 ArraySize)
{
    if (Index < 0)
        return 0;

    if (Index >= ArraySize)
        return ArraySize - 1;

    return Index;
}
