#pragma once

#include "CoreMinimal.h"
#include "CesiumCartographicPolygon.h"
#include "Subsystems/WorldSubsystem.h"
#include "CesiumClipPrism.generated.h"

/** A vertical clipping volume for tilesets using the project's MI_Prism materials.
 * Edit its footprint with the inherited Selection spline. Do not add it to a raster overlay. */
UCLASS(BlueprintType, ClassGroup=Cesium, meta=(DisplayName="Cesium Clip Prism"),
    PrioritizeCategories="Prism")
class SIMREALJAPAN_API ACesiumClipPrism : public ACesiumCartographicPolygon
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prism")
    bool bClipEnabled = true;

    /** Off cuts a hole. On shows only the parts inside keep volumes, minus any holes. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prism")
    bool bKeepInside = false;

    /** Heights are offsets from this actor's pivot by default. Enable for ellipsoid heights at the pivot. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prism")
    bool bUseEllipsoidHeight = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prism", meta=(DisplayName="Lower Height (m)"))
    double LowerHeightMeters = 0;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Prism", meta=(DisplayName="Upper Height (m)"))
    double UpperHeightMeters = 50;

    /** Current validation state. A disabled or invalid prism contributes no clipping. */
    UPROPERTY(VisibleInstanceOnly, Transient, BlueprintReadOnly, Category="Prism")
    FString ClipStatus;
};

/** Each play/editor world owns its own MPC instance, including when the same level is open in PIE. */
UCLASS()
class UTileClipSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()
public:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
    virtual bool IsTickableInEditor() const override { return true; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual TStatId GetStatId() const override;
    virtual void Tick(float DeltaTime) override;

private:
    UPROPERTY(Transient) TObjectPtr<class UMaterialParameterCollection> Parameters;
    TArray<FLinearColor> LastValues;
    double ShadowRefreshTime = 0;
};
