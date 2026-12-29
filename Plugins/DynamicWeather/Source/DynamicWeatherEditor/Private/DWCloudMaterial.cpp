#include "DWBuilder.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCloudLayer.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionVolumetricAdvancedMaterialOutput.h"

namespace DWAssets
{
bool BuildCloud(UTexture* Base,UTexture* Detail,UTexture* Curl,UTexture* Profile,UTexture* Map)
{
    const FString Leaf = TEXT("Materials/M_DWCloud");
    if (Exists(Leaf)) return true;
    FGraph G{Create<UMaterial>(Leaf)};
    G.Mat->MaterialDomain = MD_Volume;
    G.Mat->BlendMode = BLEND_Additive;
    G.Mat->bUsedWithVolumetricCloud = true;
    auto* Out = G.Mat->GetEditorOnlyData();
    auto* Pos = G.Node<UMaterialExpressionWorldPosition>(-1270,-700);
    // UE 5.5 の CloudSampleAttribute はクラスシンボルを公開しない。
    auto* H = NewObject<UMaterialExpression>(G.Mat,LoadClass<UMaterialExpression>(nullptr,TEXT("/Script/Engine.MaterialExpressionCloudSampleAttribute")));
    H->Material = G.Mat;
    H->MaterialExpressionEditorX = -1270;
    H->MaterialExpressionEditorY = -480;
    G.Mat->GetExpressionCollection().AddExpression(H);
    auto* Origin = G.Vector(TEXT("OriginM"),FLinearColor(0,0,0,0),-780);
    auto* Layer = G.Vector(TEXT("Layer"),FLinearColor(1400,2400,.52,.8),-560);
    auto* Shape = G.Vector(TEXT("Type"),FLinearColor(0,10500,1,1),-340);
    auto* Flow = G.Vector(TEXT("Flow"),FLinearColor(0,0,0,0),-120);
    auto* Noise = G.Vector(TEXT("Noise"),FLinearColor(120000,.35,.3,1),100);
    auto* Strike = G.Vector(TEXT("Bolt"),FLinearColor(0,0,0,0),320);
    auto* Rain = G.Vector(TEXT("Rain"),FLinearColor(0,0,0,0),540);
    auto* Distribution = G.Texture(Map,-210);
    auto* Mask = G.Code(TEXT(R"(
float heightM=H*(LayerData.y+RainData.w)-RainData.w;
float2 tilt=RainData.xy*min(0.,heightM);
float2 uv = (World.xy*.01-Origin.xy-Drift.xy+tilt)/Params.x+Origin.w;
float4 weather = WeatherTex.SampleLevel(WeatherTexSampler,uv,0);
float height = heightM/LayerData.y/(.74+.26*weather.a);
if(heightM<0) {
    float shaft=RainData.z*smoothstep(.12,.53,weather.b);
    return float3(shaft>.001 ? 1 : 0,shaft,heightM);
}
float coverage = saturate(LayerData.z+(weather.r-.5)*.42-.12);
return float3((height<1 && coverage>.001 && LayerData.z>0) ? 1 : 0,coverage,height);
)"),-930,-490,CMOT_Float3);
    G.Bind(Mask,TEXT("World"),Pos);
    G.Bind(Mask,TEXT("H"),H,2);
    G.Bind(Mask,TEXT("Origin"),Origin);
    G.Bind(Mask,TEXT("LayerData"),Layer);
    G.Bind(Mask,TEXT("Params"),Noise);
    G.Bind(Mask,TEXT("Drift"),Flow);
    G.Bind(Mask,TEXT("WeatherTex"),Distribution);
    G.Bind(Mask,TEXT("RainData"),Rain);
    auto* Advanced=G.Node<UMaterialExpressionVolumetricAdvancedMaterialOutput>(-340,-600);
    Advanced->ConservativeDensity.Connect(0,Mask);
    Advanced->MultiScatteringApproximationOctaveCount = 1;
    Advanced->ConstPhaseG = -.55f;
    Advanced->ConstPhaseG2 = .29f;
    Advanced->ConstPhaseBlend = .19f;
    Advanced->bRayMarchVolumeShadow = false;
    auto* Albedo=G.Node<UMaterialExpressionConstant3Vector>(-320,-40);
    Albedo->Constant=FLinearColor(.97,.977,.99);
    Out->BaseColor.Connect(0,Albedo);
    auto* Density = G.Code(TEXT(R"(
if(Gate.x<=0) return 0;
float3 localM = World*.01-Origin.xyz;
if(Gate.z<0){
    float2 location=localM.xy-Drift.xy+RainData.xy*Gate.z;
    float noisy=BaseTex.SampleLevel(BaseTexSampler,float3(location/5800,Drift.w*.0001),0).r;
    float dist=distance(World,Camera)*.01;
    return Gate.y*smoothstep(120,600,dist)*(1-smoothstep(18000,32000,dist))*smoothstep(.15,.88,noisy)*.00055;
}
float2 mapUv = (localM.xy-Drift.xy)/Params.x+Origin.w;
float kind = WeatherTex.SampleLevel(WeatherTexSampler,mapUv,0).g;
float2 uv = float2(clamp(Gate.z,.002,.998),(Style.x+.5+.75*(kind-.5))/8);
float profile = Profiles.SampleLevel(ProfilesSampler,uv,0).r;
float3 p = localM-Drift.xyz*(1+Params.y*(H*(LayerData.y+RainData.w)-RainData.w)/LayerData.y);
p.x /= Style.z;
p.z -= Drift.w;
p /= Style.y;
p.xy += (CurlTex.SampleLevel(CurlTexSampler,p.xy*2,0).rg-.5)*.085;
float mip = clamp(log2(max(1.,distance(World,Camera)*.01/24000.)),0,4);
float shape = dot(BaseTex.SampleLevel(BaseTexSampler,p,mip).rgb,float3(.75,.15,.10));
float fine = .45;
if(Params.w>.5) fine=dot(FineTex.SampleLevel(FineTexSampler,p*6+float3(0,0,Drift.w/1200),mip).rgb,float3(.55,.30,.15));
float d = saturate((shape+Gate.y-1-(1-profile)*.36)*2.45*profile-fine*Params.z*.48)*LayerData.w;
return d*Style.w*.028;
)"),-590,240);
    G.Bind(Density,TEXT("World"),Pos);
    G.Bind(Density,TEXT("H"),H,2);
    G.Bind(Density,TEXT("Origin"),Origin);
    G.Bind(Density,TEXT("RainData"),Rain);
    G.Bind(Density,TEXT("Style"),Shape);
    G.Bind(Density,TEXT("Drift"),Flow);
    G.Bind(Density,TEXT("LayerData"),Layer);
    G.Bind(Density,TEXT("Params"),Noise);
    G.Bind(Density,TEXT("WeatherTex"),Distribution);
    G.Bind(Density,TEXT("Gate"),Mask);
    G.Bind(Density,TEXT("BaseTex"),G.Texture(Base,80));
    G.Bind(Density,TEXT("FineTex"),G.Texture(Detail,320));
    G.Bind(Density,TEXT("CurlTex"),G.Texture(Curl,560));
    G.Bind(Density,TEXT("Profiles"),G.Texture(Profile,800));
    G.Bind(Density,TEXT("Camera"),G.Node<UMaterialExpressionCameraPositionWS>(-1200,1050));
    Out->SubsurfaceColor.Connect(0,Density);
    auto* Glow = G.Code(TEXT("return Flash.w*float3(.68,.78,1)*D*12000*exp(-distance(World*.01-Origin.xyz,Flash.xyz)/max(1.,RainData.x));"),-350,850,CMOT_Float3);
    G.Bind(Glow,TEXT("World"),Pos);
    G.Bind(Glow,TEXT("Flash"),Strike);
    G.Bind(Glow,TEXT("RainData"),G.Vector(TEXT("FlashRadius"),FLinearColor(1100,0,0,0),1050));
    G.Bind(Glow,TEXT("Origin"),Origin);
    G.Bind(Glow,TEXT("D"),Density);
    Out->EmissiveColor.Connect(0,Glow);
    return G.Finish();
}
}
