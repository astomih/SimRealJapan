#include "WeatherWaves.h"
#include "Interfaces/IPluginManager.h"
#include "GlobalShader.h"
#include "ShaderParameterStruct.h"
#include "RenderGraphUtils.h"
#include "RenderGraphBuilder.h"
#include "TextureResource.h"
#include "ShaderCore.h"

class FDWShaders final : public IModuleInterface
{
    virtual void StartupModule() override
    {
        const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("DynamicWeather"));
        AddShaderSourceDirectoryMapping(TEXT("/Plugin/DynamicWeather"),Plugin->GetBaseDir()/TEXT("Shaders"));
    }
};
IMPLEMENT_MODULE(FDWShaders,DynamicWeatherShaders)

class FDWRippleCS : public FGlobalShader
{
    DECLARE_GLOBAL_SHADER(FDWRippleCS);
    SHADER_USE_PARAMETER_STRUCT(FDWRippleCS,FGlobalShader);
    BEGIN_SHADER_PARAMETER_STRUCT(FParameters,)
        SHADER_PARAMETER_ARRAY(FVector4f,Impulses,[FWeatherWaveStep::Capacity])
        SHADER_PARAMETER(FIntPoint,Offset)
        SHADER_PARAMETER(int32,Count)
        SHADER_PARAMETER(int32,Size)
        SHADER_PARAMETER_RDG_TEXTURE(Texture2D,History)
        SHADER_PARAMETER_RDG_TEXTURE_UAV(RWTexture2D<float2>,Results)
    END_SHADER_PARAMETER_STRUCT()
    static bool ShouldCompilePermutation(const FGlobalShaderPermutationParameters& Params)
    {
        return IsFeatureLevelSupported(Params.Platform,ERHIFeatureLevel::SM5);
    }
};
IMPLEMENT_GLOBAL_SHADER(FDWRippleCS,"/Plugin/DynamicWeather/Private/Ripple.usf","MainCS",SF_Compute);

void FWeatherWaveStep::Dispatch(FTextureRenderTargetResource* Prev,FTextureRenderTargetResource* Next) const
{
    ENQUEUE_RENDER_COMMAND(DWRipple)([Step=*this,Prev,Next](FRHICommandListImmediate& RHICmdList)
    {
        FRDGBuilder Graph(RHICmdList);
        auto* Args=Graph.AllocParameters<FDWRippleCS::FParameters>();
        Args->History=RegisterExternalTexture(Graph,Prev->GetRenderTargetTexture(),TEXT("DW.History"));
        auto* Target=RegisterExternalTexture(Graph,Next->GetRenderTargetTexture(),TEXT("DW.Next"));
        Args->Results=Graph.CreateUAV(Target);
        Args->Offset=Step.Offset;
        Args->Count=Step.Count;
        Args->Size=Size;
        for (int32 I=0; I<Step.Count; ++I) Args->Impulses[I]=Step.Impulses[I];
        TShaderMapRef<FDWRippleCS> Shader(GetGlobalShaderMap(GMaxRHIFeatureLevel));
        FComputeShaderUtils::AddPass(Graph,RDG_EVENT_NAME("DynamicWeather.Ripple"),Shader,Args,FIntVector(Size/8,Size/8,1));
        Graph.SetTextureAccessFinal(Target,ERHIAccess::SRVMask);
        Graph.Execute();
    });
}
