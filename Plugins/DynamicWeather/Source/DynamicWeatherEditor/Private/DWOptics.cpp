#include "DWBuilder.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"

namespace DWAssets
{
bool BuildOptics()
{
    const FString Leaf=TEXT("Materials/M_DWOptics");
    if (Exists(Leaf)) return true;
    FGraph G{Create<UMaterial>(Leaf)};
    G.Mat->MaterialDomain=MD_PostProcess;
    G.Mat->BlendableLocation=BL_SceneColorAfterTonemapping;
    auto* Color=G.Node<UMaterialExpressionSceneTexture>(-900,-450);
    Color->SceneTextureId=PPI_PostProcessInput0;
    auto* Depth=G.Node<UMaterialExpressionSceneTexture>(-900,-180);
    Depth->SceneTextureId=PPI_SceneDepth;
    auto* Node=G.Code(TEXT(R"(
float3 c=InputColor.rgb;
float3 v=normalize(-ToEye);
float2 uv=GetDefaultSceneTextureUV(Parameters,14);
if(Lens.x>.001){
    float2 q=uv*float2(36,20);
    float i=floor(q.x);
    q.x+=.16*sin(q.y*1.45+Lens.y)+Lens.z*.05*sin(Lens.y);
    q.y-=Lens.y*(.55+.45*frac(sin(i*9.13)*457.));
    float3 rnd=frac(sin(mul(floor(q),float2x3(71,36,19,23,12,79)))*7239.);
    float2 d=frac(q)-(.25+.5*rnd.xy);
    d.y*=.76;
    float a=smoothstep(rnd.z,rnd.z+.12,Lens.x)*(.08+.12*rnd.x);
    float r=length(d);
    float mask=1-smoothstep(a,a+.015,r);
    float2 tap=clamp(uv-d*.024,0.001,.999);
    c=lerp(c,SceneTextureLookup(tap,14,false).rgb+.19*exp(-200*dot(d+.045,d+.045)),mask*saturate(a*24));
}
if(SceneZ.r<1.e7 || v.z<-.05) return c;
float sky=smoothstep(-.05,.09,v.z);
float night=(1-smoothstep(-.21,.02,SunDir.z))*sky*saturate(1-SkyData.z);
if(night>.001){
    float3 k=float3(0,-cos(SkyData.y),sin(SkyData.y));
    float3 s=v*cos(SkyData.x)+cross(k,v)*sin(SkyData.x)+k*dot(k,v)*(1-cos(SkyData.x));
    float3 p=s*285;
    float3 cell=floor(p);
    float rnd=frac(sin(dot(cell,float3(35.4,72.76,13.51)))*7363.);
    float flicker=.76+.24*sin(2.3*Lens.y+56*rnd);
    float stars=smoothstep(.981,1,rnd)*(1-smoothstep(.06,.33,length(frac(p)-.5)))*flicker;
    float band=exp(-12*abs(dot(s,normalize(float3(.81,.19,-.65)))));
    float arc=.062*band*(.67+.22*sin(s.x*87+s.z*26)+.11*sin(s.z*278));
    float3 m=MoonDir.xyz;
    float3 xy=(v-m)/.009;
    float r2=dot(xy,xy);
    float disk=1-smoothstep(.84,1.15,r2);
    float phase=smoothstep(-.04,.04,dot(xy-m*sqrt(saturate(1-r2)),SunDir.xyz));
    float3 light=(stars+arc)*SkyData.w*(1-disk)+disk*(.04+.88*phase)+MoonDir.w*.14*exp(-sqrt(r2)*.35);
    c+=night*float3(.84,.91,1)*light;
}
float angle=acos(clamp(dot(v,-SunDir.xyz),-1.,1.));
float3 bands=(angle-float3(.742,.722,.702))/.013;
c+=sky*SunDir.w*.27*exp(-bands*bands)*smoothstep(0,.24,SunDir.z);
return c;
)"),-420,180,CMOT_Float3);
    G.Bind(Node,TEXT("InputColor"),Color);
    G.Bind(Node,TEXT("SceneZ"),Depth);
    G.Bind(Node,TEXT("ToEye"),G.Node<UMaterialExpressionCameraVectorWS>(-900,210));
    G.Bind(Node,TEXT("SunDir"),G.Vector(TEXT("SunDir"),FLinearColor(1,0,0,0),-500));
    G.Bind(Node,TEXT("MoonDir"),G.Vector(TEXT("MoonDir"),FLinearColor(-1,0,0,0),-220));
    G.Bind(Node,TEXT("SkyData"),G.Vector(TEXT("SkyData"),FLinearColor(0,0,0,1),80));
    G.Bind(Node,TEXT("Lens"),G.Vector(TEXT("Lens"),FLinearColor::Black,420));
    G.Mat->GetEditorOnlyData()->EmissiveColor.Connect(0,Node);
    return G.Finish();
}
}
