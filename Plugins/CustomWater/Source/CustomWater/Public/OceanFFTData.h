#pragma once

#include "CoreMinimal.h"

#define BUTTERFLY_COUNT 6

#define GRID_SIZE 64
#define NUM_CASCADES 4
#define PING_PONG_SLOTS 4

#define BATCH_COUNT 32

struct FOceanFFTData
{

public:

    const int32 GridSize = GRID_SIZE;
    const int32 NumCascades = NUM_CASCADES;

    const int32 HalfGridSize = GRID_SIZE / 2;
    const float DisplacementFactor = 1.0f;

    const int32 ButterflyCount = BUTTERFLY_COUNT;

    // per cascade params

    double Choppiness[NUM_CASCADES] = { 1.5, 1.5, 1.5, 1.5 };
    double PatchLength[NUM_CASCADES] = { 10.f, 28.f, 432.f, 2000.f };

    // misc params
    float RepeatPeriod = 1000.f;
    float Gravity = 9.8f;
    float BaseFrequency = 2.f * PI / RepeatPeriod;


    // grids that contain calculation data
    float FFTGridDispXReal[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float FFTGridDispXImag[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float FFTGridDispYReal[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float FFTGridDispYImag[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float FFTGridDispZReal[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float FFTGridDispZImag[GRID_SIZE * GRID_SIZE * NUM_CASCADES];

    float DisplacementGridX[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float DisplacementGridY[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float DisplacementGridZ[GRID_SIZE * GRID_SIZE * NUM_CASCADES];

    float SpectrumGridX[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float SpectrumGridY[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float SpectrumGridZ[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
    float SpectrumGridW[GRID_SIZE * GRID_SIZE * NUM_CASCADES];
};
