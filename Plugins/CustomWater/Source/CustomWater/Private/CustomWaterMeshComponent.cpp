// Copyright Epic Games, Inc. All Rights Reserved.

#include "CustomWaterMeshComponent.h"
#include "EngineUtils.h"
#include "MaterialDomain.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "PhysicsEngine/BodySetup.h"
#include "CustomWaterMeshSceneProxy.h"
#include "CustomWaterModule.h"
#include "CustomWaterUtils.h"
#include "WaterActor.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CustomWaterMeshComponent)

/** Scalability CVars*/
static TAutoConsoleVariable<int32> CVarCustomWaterMeshLODCountBias(
	TEXT("r.CustomWater.WaterMesh.LODCountBias"), 0,
	TEXT("This value is added to the LOD Count of each Water Mesh Component. Negative values will lower the quality(fewer and larger water tiles at the bottom level of the water quadtree), higher values will increase quality (more and smaller water tiles at the bottom level of the water quadtree)"),
	ECVF_Scalability);

static TAutoConsoleVariable<int32> CVarCustomWaterMeshTessFactorBias(
	TEXT("r.CustomWater.WaterMesh.TessFactorBias"), 0,
	TEXT("This value is added to the tessellation factor of each Mesh Component. Negative values will lower the overall density/resolution or the vertex grid, higher values will increase the density/resolution "),
	ECVF_Scalability);

static TAutoConsoleVariable<float> CVarCustomWaterMeshLODScaleBias(
	TEXT("r.CustomWater.WaterMesh.LODScaleBias"), 0.0f,
	TEXT("This value is added to the LOD Scale of each Mesh Component. Negative values will lower the overall density/resolution or the vertex grid and make the LODs smaller, higher values will increase the density/resolution and make the LODs larger. Smallest value is -0.5. That will make the inner LOD as tight and optimized as possible"),
	ECVF_Scalability);

/** Debug CVars */
static TAutoConsoleVariable<int32> CVarCustomWaterMeshShowTileGenerationGeometry(
	TEXT("r.CustomWater.WaterMesh.ShowTileGenerationGeometry"),
	0,
	TEXT("This debug option will display the geometry used for intersecting the water grid and generating tiles"),
	ECVF_Default
);

static TAutoConsoleVariable<int32> CVarCustomWaterMeshForceRebuildMeshPerFrame(
	TEXT("r.CustomWater.WaterMesh.ForceRebuildMeshPerFrame"),
	0,
	TEXT("Force rebuilding the entire mesh each frame"),
	ECVF_Default
);

TAutoConsoleVariable<int32> CVarCustomWaterMeshEnabled(
	TEXT("r.CustomWater.WaterMesh.Enabled"),
	1,
	TEXT("If the water mesh is enabled or disabled. This affects both rendering and the water tile generation"),
	ECVF_RenderThreadSafe
);

TAutoConsoleVariable<int32> CVarCustomWaterEnabled(
	TEXT("r.CustomWater.Water.Enabled"),
	1,
	TEXT("Water"),
	ECVF_RenderThreadSafe
);

extern TAutoConsoleVariable<float> CVarCustomWaterSplineResampleMaxDistance;


// ----------------------------------------------------------------------------------

UCustomWaterMeshComponent::UCustomWaterMeshComponent()
{
	bAutoActivate = true;
	bHasPerInstanceHitProxies = true;

	SetMobility(EComponentMobility::Static);
}

void UCustomWaterMeshComponent::PostLoad()
{
	Super::PostLoad();
}

void UCustomWaterMeshComponent::CollectPSOPrecacheData(const FPSOPrecacheParams& BasePrecachePSOParams, FMaterialInterfacePSOPrecacheParamsList& OutParams)
{
	const FVertexFactoryType* WaterVertexFactoryType = GetCustomWaterVertexFactoryType(/*bWithWaterSelectionSupport = */ false);
	if (FarDistanceMaterial)
	{
		FMaterialInterfacePSOPrecacheParams& ComponentParams = OutParams[OutParams.AddDefaulted()];
		ComponentParams.Priority = EPSOPrecachePriority::High;
		ComponentParams.MaterialInterface = FarDistanceMaterial;
		ComponentParams.VertexFactoryDataList.Add(FPSOPrecacheVertexFactoryData(WaterVertexFactoryType));
		ComponentParams.PSOPrecacheParams = BasePrecachePSOParams;
	}
	for (UMaterialInterface* MaterialInterface : UsedMaterials)
	{
		if (MaterialInterface)
		{
			FMaterialInterfacePSOPrecacheParams& ComponentParams = OutParams[OutParams.AddDefaulted()];
			ComponentParams.Priority = EPSOPrecachePriority::High;
			ComponentParams.MaterialInterface = MaterialInterface;
			ComponentParams.VertexFactoryDataList.Add(FPSOPrecacheVertexFactoryData(WaterVertexFactoryType));
			ComponentParams.PSOPrecacheParams = BasePrecachePSOParams;
		}
	}
}

void UCustomWaterMeshComponent::PostInitProperties()
{
	Super::PostInitProperties();

	UpdateBounds();
	MarkRenderTransformDirty();
}

FPrimitiveSceneProxy* UCustomWaterMeshComponent::CreateSceneProxy()
{
	// Early out
	if (!bIsEnabled)
	{
		return nullptr;
	}

	return new FCustomWaterMeshSceneProxy(this);
}

void UCustomWaterMeshComponent::GetUsedMaterials(TArray<UMaterialInterface*>& OutMaterials, bool bGetDebugMaterials) const
{
	for (UMaterialInterface* Mat : UsedMaterials)
	{
		if (Mat)
		{
			OutMaterials.Add(Mat);
		}
	}
}

void UCustomWaterMeshComponent::SetMaterial(int32 ElementIndex, UMaterialInterface* Material)
{
	UE_LOG(LogCustomWater, Warning, TEXT("SetMaterial is not compatible with UCustomWaterMeshComponent since all materials on this component are auto-populated from the Water Bodies contained within it."));
}

#if WITH_EDITOR

bool UCustomWaterMeshComponent::ShouldRenderSelected() const
{
	return true;
}

#endif // WITH_EDITOR

FMaterialRelevance UCustomWaterMeshComponent::GetWaterMaterialRelevance(ERHIFeatureLevel::Type InFeatureLevel) const
{
	// Combine the material relevance for all materials.
	FMaterialRelevance Result;
	for (UMaterialInterface* Mat : UsedMaterials)
	{
		Result |= Mat->GetRelevance_Concurrent(InFeatureLevel);
	}

	return Result;
}

void UCustomWaterMeshComponent::PushTessellatedWaterMeshBoundsToPoxy(const FBox2D& TessellatedWaterMeshBounds)
{
	if (SceneProxy)
	{
		static_cast<FCustomWaterMeshSceneProxy*>(SceneProxy)->OnTessellatedWaterMeshBoundsChanged_GameThread(TessellatedWaterMeshBounds);
	}
}

void UCustomWaterMeshComponent::SetExtentInTiles(FIntPoint NewExtentInTiles)
{
	ExtentInTiles = NewExtentInTiles;
	MarkWaterMeshGridDirty();
	MarkRenderStateDirty();
}

void UCustomWaterMeshComponent::SetTileSize(float NewTileSize)
{
	TileSize = NewTileSize;
	MarkWaterMeshGridDirty();
	MarkRenderStateDirty();
}

FBoxSphereBounds UCustomWaterMeshComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	// Always return valid bounds (tree is initialized with invalid bounds and if nothing is inserted, the tree bounds will stay invalid)
	FBox NewBounds = WaterQuadTree.GetBounds();

	if (NewBounds.Min.Z >= NewBounds.Max.Z)
	{
		NewBounds.Min.Z = 0.0f;
		NewBounds.Max.Z = 100.0f;
	}
	// Add the far distance to the bounds if it's valid
	if (FarDistanceMaterial)
	{
		NewBounds = NewBounds.ExpandBy(FVector(FarDistanceMeshExtent, FarDistanceMeshExtent, 0.0f));
	}
	return NewBounds;
}

static bool IsMaterialUsedWithWater(const UMaterialInterface* InMaterial)
{
	return (InMaterial && InMaterial->CheckMaterialUsage_Concurrent(EMaterialUsage::MATUSAGE_Water));
}

void UCustomWaterMeshComponent::RebuildWaterMesh(float InTileSize, const FIntPoint& InExtentInTiles)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(RebuildWaterMesh);

	AActor* Actor = GetOwner <AActor>();
	AWaterActor* WaterActor = Cast<AWaterActor>(Actor);
    if (!IsValid(WaterActor)) return;
	FVector ActorLocation = WaterActor->GetActorLocation();
	FVector2D ActorPosition = FVector2D(ActorLocation.X, ActorLocation.Y);

	// Position snapped to the grid
	const FVector2D GridPosition = FVector2D(FMath::GridSnap<FVector::FReal>(GetComponentLocation().X, InTileSize), FMath::GridSnap<FVector::FReal>(GetComponentLocation().Y, InTileSize));
	const FVector2D WorldExtent = FVector2D(InTileSize * InExtentInTiles.X, InTileSize * InExtentInTiles.Y);

	const FBox2D WaterWorldBox = FBox2D(-WorldExtent + GridPosition, WorldExtent + GridPosition);

	// This resets the tree to an initial state, ready for node insertion
	WaterQuadTree.InitTree(WaterWorldBox, InTileSize, InExtentInTiles);

	UsedMaterials.Empty();

	float FarMeshHeight = GetComponentLocation().Z;

	FCustomWaterBodyRenderData RenderData;

	const ECustomWaterBodyType WaterBodyType = ECustomWaterBodyType::Ocean;

	//Assign material instance
	UMaterialInstanceDynamic* WaterMaterial = WaterActor->GetWaterMaterialInstance();
	RenderData.Material = UMaterial::GetDefaultMaterial(MD_Surface);

	if (WaterMaterial != nullptr)
	{
		RenderData.Material = WaterMaterial;
		if (!IsMaterialUsedWithWater(RenderData.Material))
		{
			RenderData.Material = UMaterial::GetDefaultMaterial(MD_Surface);
		}
		UsedMaterials.Add(RenderData.Material);
	}

	//Min and max user defined priority range.
	const int32 MinPriority = -8192;
	const int32 MaxPriority = 8191;
	RenderData.Priority = 1;
	RenderData.WaterBodyIndex = 1;
	RenderData.SurfaceBaseHeight = Actor->GetActorLocation().Z;
	RenderData.WaterBodyType = static_cast<int8>(WaterBodyType);
#if WITH_WATER_SELECTION_SUPPORT
	RenderData.HitProxy = new HActor(Actor, nullptr);
	RenderData.bWaterBodySelected = Actor->IsSelected();
#endif

	uint32 WaterBodyRenderDataIndex = WaterQuadTree.AddWaterBodyRenderData(RenderData);

	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Ocean);

		const double Height = ActorLocation.Z;
        // Cover the configured rectangle. The material masks out land, so the
        // quadtree can still merge distant tiles without changing the coastline.
        const double WaveBounds = FMath::Max(100.0, WaterActor->SeaState.Hs * 200.0);
        const FBox OceanBounds(FVector(WaterWorldBox.Min + FVector2D(1.0,1.0), Height - WaveBounds),
                               FVector(WaterWorldBox.Max - FVector2D(1.0,1.0), Height + WaveBounds));
        WaterQuadTree.AddWaterTilesInsideBounds(OceanBounds, WaterBodyRenderDataIndex);
        FarMeshHeight = Height - WaveBounds;
    }

    if (bUseFarMesh && IsMaterialUsedWithWater(FarDistanceMaterial) && FarDistanceMeshExtent > 0.0f)
    {
        UsedMaterials.Add(FarDistanceMaterial);
        WaterQuadTree.AddFarMesh(FarDistanceMaterial, FarDistanceMeshExtent, FarMeshHeight, CenterMeshExtent, ActorPosition);
    }

    WaterQuadTree.Unlock(true);

	MarkRenderStateDirty();
}

void UCustomWaterMeshComponent::Update()
{
	bIsEnabled = FCustomWaterUtils::IsWaterMeshEnabled(/*bIsRenderThread = */false);

	// Early out
	if (!bIsEnabled)
	{
		return;
	}

	const int32 NewLODCountBias = CVarCustomWaterMeshLODCountBias.GetValueOnGameThread();
	const int32 NewTessFactorBias = CVarCustomWaterMeshTessFactorBias.GetValueOnGameThread();
	const float NewLODScaleBias = CVarCustomWaterMeshLODScaleBias.GetValueOnGameThread();
	if (bNeedsRebuild
		|| !!CVarCustomWaterMeshShowTileGenerationGeometry.GetValueOnGameThread()
		|| !!CVarCustomWaterMeshForceRebuildMeshPerFrame.GetValueOnGameThread()
		|| (NewLODCountBias != LODCountBiasScalability)
		|| (NewTessFactorBias != TessFactorBiasScalability)
		|| (NewLODScaleBias != LODScaleBiasScalability))
	{
		LODCountBiasScalability = NewLODCountBias;
		TessFactorBiasScalability = NewTessFactorBias;
		LODScaleBiasScalability = NewLODScaleBias;
		const float LODCountBiasFactor = FMath::Pow(2.0f, (float)LODCountBiasScalability);
		RebuildWaterMesh(TileSize / LODCountBiasFactor, FIntPoint(FMath::CeilToInt(ExtentInTiles.X * LODCountBiasFactor), FMath::CeilToInt(ExtentInTiles.Y * LODCountBiasFactor)));
		PrecachePSOs();
		bNeedsRebuild = false;
	}
}


#if WITH_EDITOR
void UCustomWaterMeshComponent::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	FProperty* PropertyThatChanged = PropertyChangedEvent.MemberProperty;
	if (PropertyThatChanged)
	{
		const FName PropertyName = PropertyThatChanged->GetFName();

		// Properties that needs the scene proxy to be rebuilt
		if (PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, LODScale)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, TessellationFactor)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, TileSize)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, ExtentInTiles)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, ForceCollapseDensityLevel)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, FarDistanceMaterial)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, FarDistanceMeshExtent)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, CenterMeshExtent)
			|| PropertyName == GET_MEMBER_NAME_CHECKED(UCustomWaterMeshComponent, bUseFarMesh))
		{
			MarkWaterMeshGridDirty();
			MarkRenderStateDirty();
		}
	}
}
#endif
