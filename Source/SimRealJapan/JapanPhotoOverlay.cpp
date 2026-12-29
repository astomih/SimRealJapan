#include "JapanPhotoOverlay.h"
#include "CesiumGeospatial/WebMercatorProjection.h"
#include "CesiumRasterOverlays/CreateRasterOverlayTileProviderParameters.h"
#include "CesiumRasterOverlays/QuadtreeRasterOverlayTileProvider.h"
#include "CesiumRasterOverlays/RasterOverlay.h"

namespace
{
using namespace CesiumRasterOverlays;
using CesiumUtility::IntrusivePointer;

// The whole of Japan fits inside XYZ 2/3/1. Use that image as the root so
// Cesium never needs a global mosaic (GSI does not provide all world tiles).
class FJapanPhotoProvider final : public QuadtreeRasterOverlayTileProvider
{
public:
    FJapanPhotoProvider(const RasterOverlay* Owner, const CreateRasterOverlayTileProviderParameters& Params,
                        const CesiumGeospatial::WebMercatorProjection& Projection, const CesiumGeometry::Rectangle& Root)
        : QuadtreeRasterOverlayTileProvider(IntrusivePointer<const RasterOverlay>(Owner),Params,Projection,
            CesiumGeometry::QuadtreeTilingScheme(Root,1,1),Root,0,16,256,256) {}

    CesiumAsync::Future<LoadedRasterOverlayImage> loadQuadtreeTileImage(
        const CesiumGeometry::QuadtreeTileID& Id) const override
    {
        const uint32 N = 1u << Id.level;
        const uint32 X = 3*N + Id.x;
        const uint32 Y = 2*N - Id.y - 1;
        const auto Url = std::string("https://cyberjapandata.gsi.go.jp/xyz/seamlessphoto/")
            + std::to_string(Id.level+2) + "/" + std::to_string(X) + "/" + std::to_string(Y) + ".jpg";
        LoadTileImageFromUrlOptions Options;
        Options.rectangle = getTilingScheme().tileToRectangle(Id);
        Options.moreDetailAvailable = Id.level < getMaximumLevel();
        return loadTileImageFromUrl(Url,{},std::move(Options));
    }
};

class FJapanPhotos final : public RasterOverlay
{
public:
    using RasterOverlay::RasterOverlay;
    CesiumAsync::Future<CreateTileProviderResult> createTileProvider(
        const CreateRasterOverlayTileProviderParameters& Params) const override
    {
        const auto& Ellipsoid = getOptions().ellipsoid;
        const CesiumGeospatial::WebMercatorProjection Projection(Ellipsoid);
        const CesiumGeometry::QuadtreeTilingScheme World(Projection.computeMaximumProjectedRectangle(Ellipsoid),1,1);
        const auto Root = World.tileToRectangle(CesiumGeometry::QuadtreeTileID(2,3,2));
        IntrusivePointer<RasterOverlayTileProvider> Provider(new FJapanPhotoProvider(this,Params,Projection,Root));
        return Params.externals.asyncSystem.createResolvedFuture(CreateTileProviderResult(std::move(Provider)));
    }
};
}

std::unique_ptr<CesiumRasterOverlays::RasterOverlay> UJapanPhotoOverlay::CreateOverlay(
    const CesiumRasterOverlays::RasterOverlayOptions& Options)
{
    return std::make_unique<FJapanPhotos>(TCHAR_TO_UTF8(*MaterialLayerKey),Options);
}
