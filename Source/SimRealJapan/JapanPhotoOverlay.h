#pragma once
#include "CesiumRasterOverlay.h"
#include "JapanPhotoOverlay.generated.h"

/** Limit tile requests to Japan without changing the worldwide XYZ tile numbering. */
UCLASS()
class UJapanPhotoOverlay : public UCesiumRasterOverlay
{
    GENERATED_BODY()
protected:
    virtual std::unique_ptr<CesiumRasterOverlays::RasterOverlay> CreateOverlay(
        const CesiumRasterOverlays::RasterOverlayOptions& Options) override;
};
