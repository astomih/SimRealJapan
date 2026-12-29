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
    auto* Upper=G.Vector(TEXT("UpperLayer"),FLinearColor(2400,6800,1100,0),760);
    auto* UpperFlow=G.Vector(TEXT("UpperFlow"),FLinearColor::Black,980);
    auto* Distribution = G.Texture(Map,-210);
    auto* Mask = G.Code(TEXT(R"(
float heightM=H*Upper.x-RainData.w;
if(Upper.w>0 && heightM>=Upper.y)
{
    float cirrusZ=(heightM-Upper.y)/Upper.z;
    return float3(cirrusZ<1 ? 2 : 0,Upper.w,cirrusZ);
}
if(heightM>=LayerData.y) return 0;
float2 tilt=RainData.xy*min(0.,heightM);
float2 uv = (World.xy*.01-Origin.xy-Drift.xy+tilt)/Params.x+Origin.w;
float4 weather = WeatherTex.SampleLevel(WeatherTexSampler,uv,HighWind.w);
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
    G.Bind(Mask,TEXT("Upper"),Upper);
    G.Bind(Mask,TEXT("HighWind"),UpperFlow);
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
if(Gate.x>1.5){
    float3 location=localM-HighWind.xyz;
    float3 plane=location/float3(52000.,9800.,7500.);
    plane.x+=Gate.z*.065;
    plane.y+=(CurlTex.SampleLevel(CurlTexSampler,plane.xy*.7,0).g-.5)*.12;
    float cover=WeatherTex.SampleLevel(WeatherTexSampler,location.xy/Params.x+Origin.w+.37,HighWind.w).r;
    float cirrus=BaseTex.SampleLevel(BaseTexSampler,plane,0).r;
    float filament=FineTex.SampleLevel(FineTexSampler,plane*5,0).g;
    float d=saturate((.8*cirrus+.2*filament+Gate.y+(cover-.5)*.4-1)*2);
    return d*4*Gate.z*(1-Gate.z)*.32*.004;
}
if(Gate.z<0){
    float2 location=localM.xy-Drift.xy+RainData.xy*Gate.z;
    float noisy=BaseTex.SampleLevel(BaseTexSampler,float3(location/5800,Drift.w*.0001),0).r;
    float dist=distance(World,Camera)*.01;
    return Gate.y*smoothstep(120,600,dist)*(1-smoothstep(18000,32000,dist))*smoothstep(.15,.88,noisy)*.00055;
}
float2 mapUv = (localM.xy-Drift.xy)/Params.x+Origin.w;
float kind = WeatherTex.SampleLevel(WeatherTexSampler,mapUv,HighWind.w).g;
float profile=0;
[unroll] for(int i=0;i<8;++i){
    float weight=i<4 ? MixLo[i%4] : MixHi[i%4];
    if(weight>0){
        float2 uv=float2(clamp(Gate.z,.002,.998),(i+.5+.75*(kind-.5))/8);
        profile+=weight*Profiles.SampleLevel(ProfilesSampler,uv,0).r;
    }
}
float3 p = localM-Drift.xyz*(1+Params.y*(H*Upper.x-RainData.w)/LayerData.y);
p.x /= Style.z;
p.z -= Drift.w;
p /= Style.y;
float2 region=BaseTex.SampleLevel(BaseTexSampler,p*.317,0).rg;
p.xy+=(region-.5)*.21;
p.xy += (CurlTex.SampleLevel(CurlTexSampler,p.xy*2,0).rg-.5)*.085;
float rangeM=distance(World,Camera)*.01;
float mip=clamp(log2(max(1.,rangeM/10500.)),0,4);
float3 q=float3(1.41*p.x-1.13*p.y,1.13*p.x+1.41*p.y,1.81*p.z);
float octave=BaseTex.SampleLevel(BaseTexSampler,q,mip).r;
float shape=dot(BaseTex.SampleLevel(BaseTexSampler,p,mip).rgb,float3(.57,.13,.08))+.22*octave+.12*(region.r-.5);
float fine = .45;
if(Params.w>.5 && rangeM<70000.) fine=dot(FineTex.SampleLevel(FineTexSampler,p*6+float3(0,0,Drift.w/1200),mip).rgb,float3(.55,.30,.15));
float d = saturate((shape+Gate.y-1-(1-profile)*.36)*2.45*profile-fine*Params.z*.48)*LayerData.w;
return d*Style.w*.010*(1-smoothstep(85000,154000,rangeM));
)"),-590,240);
    G.Bind(Density,TEXT("World"),Pos);
    G.Bind(Density,TEXT("H"),H,2);
    G.Bind(Density,TEXT("Origin"),Origin);
    G.Bind(Density,TEXT("RainData"),Rain);
    G.Bind(Density,TEXT("Upper"),Upper);
    G.Bind(Density,TEXT("HighWind"),UpperFlow);
    G.Bind(Density,TEXT("MixLo"),G.Vector(TEXT("MixA"),FLinearColor(1,0,0,0),1200));
    G.Bind(Density,TEXT("MixHi"),G.Vector(TEXT("MixB"),FLinearColor(0,0,0,0),1420));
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
