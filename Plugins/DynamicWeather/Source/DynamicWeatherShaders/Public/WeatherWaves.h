#pragma once
#include "CoreMinimal.h"

struct FWeatherWaveStep
{
    static constexpr int32 Size=256;
    static constexpr int32 Capacity=16;
    FVector4f Impulses[Capacity];
    FWeatherWaveStep() { for (auto& V : Impulses) V=FVector4f(0,0,0,0); }
    int32 Count=0;
    FIntPoint Offset=FIntPoint::ZeroValue;
    DYNAMICWEATHERSHADERS_API void Dispatch(class FTextureRenderTargetResource* Prev,class FTextureRenderTargetResource* Next) const;
};
