// Copyright Epic Games, Inc. All Rights Reserved.

#include "CustomWaterVertexFactory.h"
#include "DataDrivenShaderPlatformInfo.h"
#include "MeshDrawShaderBindings.h"
#include "MeshBatch.h"
#include "MeshMaterialShader.h"
#include "RenderUtils.h"

IMPLEMENT_GLOBAL_SHADER_PARAMETER_STRUCT(FCustomWaterVertexFactoryParameters, "CustomWaterVF");
IMPLEMENT_GLOBAL_SHADER_PARAMETER_STRUCT(FCustomWaterVertexFactoryRaytracingParameters, "CustomWaterRaytracingVF");

/**
 * Shader parameters for water vertex factory.
 */
template <bool bWithWaterSelectionSupport>
class TCustomWaterVertexFactoryShaderParameters : public FVertexFactoryShaderParameters
{
	DECLARE_TYPE_LAYOUT(TCustomWaterVertexFactoryShaderParameters<bWithWaterSelectionSupport>, NonVirtual);

public:
	using WaterVertexFactoryType = TCustomWaterVertexFactory<bWithWaterSelectionSupport>;
	using WaterMeshUserDataType = TCustomWaterMeshUserData<bWithWaterSelectionSupport>;
	using WaterInstanceDataBuffersType = TCustomWaterInstanceDataBuffers<bWithWaterSelectionSupport>;

	void Bind(const FShaderParameterMap& ParameterMap)
	{
	}

	void GetElementShaderBindings(
		const class FSceneInterface* Scene,
		const class FSceneView* View,
		const class FMeshMaterialShader* Shader,
		const EVertexInputStreamType InputStreamType,
		ERHIFeatureLevel::Type FeatureLevel,
		const class FVertexFactory* InVertexFactory,
		const struct FMeshBatchElement& BatchElement,
		class FMeshDrawSingleShaderBindings& ShaderBindings,
		FVertexInputStreamArray& VertexStreams) const
	{
		WaterVertexFactoryType* VertexFactory = (WaterVertexFactoryType*)InVertexFactory;

		const WaterMeshUserDataType* WaterMeshUserData = (const WaterMeshUserDataType*)BatchElement.UserData;

		const WaterInstanceDataBuffersType* InstanceDataBuffers = WaterMeshUserData->InstanceDataBuffers;

		const int32 InstanceOffsetValue = BatchElement.UserIndex;

		ShaderBindings.Add(Shader->GetUniformBufferParameter<FCustomWaterVertexFactoryParameters>(), VertexFactory->GetWaterVertexFactoryUniformBuffer(WaterMeshUserData->RenderGroupType));

#if RHI_RAYTRACING
		if (IsRayTracingEnabled())
		{
			ShaderBindings.Add(Shader->GetUniformBufferParameter<FCustomWaterVertexFactoryRaytracingParameters>(), WaterMeshUserData->WaterVertexFactoryRaytracingVFUniformBuffer);
		}
#endif

		if (VertexStreams.Num() > 0)
		{
			for (int32 i = 0; i < WaterInstanceDataBuffersType::NumBuffers; ++i)
			{
				FVertexInputStream* InstanceInputStream = VertexStreams.FindByPredicate([i](const FVertexInputStream& InStream) { return InStream.StreamIndex == i+1; });
				check(InstanceInputStream);

				// Bind vertex buffer
				check(InstanceDataBuffers->GetBuffer(i));
				InstanceInputStream->VertexBuffer = InstanceDataBuffers->GetBuffer(i);
			}

			if (InstanceOffsetValue > 0)
			{
				VertexFactory->OffsetInstanceStreams(InstanceOffsetValue, InputStreamType, VertexStreams);
			}
		}
	}
};

// ----------------------------------------------------------------------------------

// Always implement the basic vertex factory so that it's there for both editor and non-editor builds :
IMPLEMENT_TEMPLATE_TYPE_LAYOUT(template<>, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ false>);
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ false>, SF_Vertex, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ false>);
#if RHI_RAYTRACING
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ false>, SF_Compute, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ false>);
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ false>, SF_RayHitGroup, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ false>);
#endif // RHI_RAYTRACING
IMPLEMENT_TEMPLATE_VERTEX_FACTORY_TYPE(template<>, TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ false>, "/Plugin/CustomWater/Private/WaterMeshVertexFactory.ush",
	  EVertexFactoryFlags::UsedWithMaterials
	| EVertexFactoryFlags::SupportsDynamicLighting
	| EVertexFactoryFlags::SupportsPrecisePrevWorldPos
	| EVertexFactoryFlags::SupportsPrimitiveIdStream
	| EVertexFactoryFlags::SupportsRayTracing
	| EVertexFactoryFlags::SupportsRayTracingDynamicGeometry
	| EVertexFactoryFlags::SupportsPSOPrecaching
);

#if WITH_WATER_SELECTION_SUPPORT

// In editor builds, also implement the vertex factory that supports water selection:
IMPLEMENT_TEMPLATE_TYPE_LAYOUT(template<>, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ true>);
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ true>, SF_Vertex, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ true>);
#if RHI_RAYTRACING
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ true>, SF_Compute, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ true>);
IMPLEMENT_VERTEX_FACTORY_PARAMETER_TYPE(TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ true>, SF_RayHitGroup, TCustomWaterVertexFactoryShaderParameters</*bWithWaterSelectionSupport = */ true>);
#endif
IMPLEMENT_TEMPLATE_VERTEX_FACTORY_TYPE(template<>, TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ true>, "/Plugin/CustomWater/Private/WaterMeshVertexFactory.ush",
	  EVertexFactoryFlags::UsedWithMaterials
	| EVertexFactoryFlags::SupportsDynamicLighting
	| EVertexFactoryFlags::SupportsPrecisePrevWorldPos
	| EVertexFactoryFlags::SupportsPrimitiveIdStream
	| EVertexFactoryFlags::SupportsRayTracing
	| EVertexFactoryFlags::SupportsRayTracingDynamicGeometry
	| EVertexFactoryFlags::SupportsPSOPrecaching
);

#endif // WITH_WATER_SELECTION_SUPPORT

const FVertexFactoryType* GetCustomWaterVertexFactoryType(bool bWithWaterSelectionSupport)
{
#if WITH_WATER_SELECTION_SUPPORT
	if (bWithWaterSelectionSupport)
	{
		return &TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ true>::StaticType;
	}
	else
#endif // WITH_WATER_SELECTION_SUPPORT
	{
		check(!bWithWaterSelectionSupport);
		return &TCustomWaterVertexFactory</*bWithWaterSelectionSupport = */ false>::StaticType;
	}
}
