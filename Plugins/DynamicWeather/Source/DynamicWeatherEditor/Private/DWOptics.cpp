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
if(Overlay.x>.5){
    float2 vp=GetViewportUV(Parameters);
    float2 coord=float2(vp.x-1,vp.y)*View.ViewSizeAndInvSize.xy/(min(View.ViewSizeAndInvSize.x,View.ViewSizeAndInvSize.y)*.32)+float2(1.06,-.06);
    float r=max(abs(coord.x-.5),abs(coord.y-.5));
    if(r<.509){
        if(r>.5) return float3(.025,.034,.049);
        float2 d=abs(coord-.5);
        if(min(d.x,d.y)<.004 && max(d.x,d.y)<.042) return float3(1,.84,.27);
        if(Overlay.x<1.5){
            float4 field=Map.SampleLevel(MapSampler,coord-.5+Overlay.yz,0);
            float3 key=float3(field.r,field.g,field.b);
            return key*(.45+.55*field.a);
        }
        if(Grid.w<1) return float3(.16,.08,.035);
        float z=Grid.z-Roof.SampleLevel(RoofSampler,coord,0).r-Overlay.w;
        return lerp(float3(.065,.26,.37),float3(1,.58,.14),smoothstep(-10,20,z))*(.58+.42*saturate(abs(z)*.001));
    }
}
if(Lens.x>.001){
    float2 vp=GetViewportUV(Parameters);
    float2 aspect=float2(View.ViewSizeAndInvSize.x*View.ViewSizeAndInvSize.w,1);
    float2 flow=vp*aspect-float2(Lens.z*.0035,.14)*Lens.y;
    float2 slope=0;
    float film=0;
    [unroll] for(int layer=0;layer<3;++layer){
        float2 q=flow*(9+layer*7)+float2(17,35)*layer;
        q.y+=Lens.y*(.16+layer*1.14);
        q.x+=.15*sin(q.y+Lens.y*.48);
        float3 rnd=frac(sin(mul(floor(q),float2x3(71,36,19,23,12,79)))*7239.);
        float2 d=frac(q)-(.22+.56*rnd.xy);
        d.y*=.79;
        float radius=.035+.105*rnd.y*rnd.y;
        float2 n=d/radius;
        float h=saturate(1-dot(n,n))*smoothstep(rnd.z,rnd.z+.18,Lens.x*.54);
        slope+=n*h;
        film+=h*h;
    }
    float2 tap=clamp(uv-slope*.035/aspect,.001,.999);
    float gloss=pow(saturate(dot(slope,float2(-1.6,-1.7))),4)*.16;
    c=lerp(c,SceneTextureLookup(tap,14,false).rgb*(.87+.12*saturate(film))+gloss,smoothstep(.01,.18,film));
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
    G.Bind(Node,TEXT("Overlay"),G.Vector(TEXT("Overlay"),FLinearColor(0,0,0,0),-850));
    G.Bind(Node,TEXT("Grid"),G.Vector(TEXT("RoofGrid"),FLinearColor(0,0,0,0),760));
    G.Bind(Node,TEXT("Roof"),G.RoofTexture());
    G.Bind(Node,TEXT("Map"),G.Texture(LoadObject<UTexture2D>(nullptr,TEXT("/DynamicWeather/Textures/T_WeatherMap.T_WeatherMap")),1230));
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
