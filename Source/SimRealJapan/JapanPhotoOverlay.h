#pragma once
#include "CesiumIonRasterOverlay.h"
#include "JapanPhotoOverlay.generated.h"

UCLASS(Transient)
class UJapanIonPhotoOverlay : public UCesiumIonRasterOverlay
{
    GENERATED_BODY()
public:
    UJapanIonPhotoOverlay() { ShowCreditsOnScreen = true; }
};

/** Limit tile requests to Japan without changing the worldwide XYZ tile numbering. */
UCLASS()
class UJapanPhotoOverlay : public UCesiumRasterOverlay
{
    GENERATED_BODY()
protected:
    virtual std::unique_ptr<CesiumRasterOverlays::RasterOverlay> CreateOverlay(
        const CesiumRasterOverlays::RasterOverlayOptions& Options) override;
};
