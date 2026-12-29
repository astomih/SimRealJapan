#include "DWBuilder.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialExpressionCollectionParameter.h"
#include "Materials/MaterialExpressionFunctionOutput.h"
#include "Materials/MaterialExpressionFunctionInput.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialFunction.h"

namespace DWAssets
{
static bool Function(UMaterialParameterCollection* MPC,const FString& Id,const TCHAR* Body)
{
    const FString Leaf = TEXT("MaterialFunctions/MF_Weather")+Id;
    if (Exists(Leaf)) return true;
    auto* F=Create<UMaterialFunction>(Leaf);
    auto Add = [&](UMaterialExpression* E,int X,int Y)
    {
        E->Function=F;
        E->MaterialExpressionEditorX=X;
        E->MaterialExpressionEditorY=Y;
        F->GetExpressionCollection().AddExpression(E);
    };
    auto* Expr=NewObject<UMaterialExpressionCustom>(F);
    Add(Expr,-350,0);
    Expr->Inputs.Reset();
    Expr->Code=Body;
    Expr->OutputType=Id==TEXT("Ripple") ? CMOT_Float3 : CMOT_Float1;
    for (int I=0; I<2; ++I)
    {
        auto* V=NewObject<UMaterialExpressionCollectionParameter>(F);
        Add(V,-860,I*160);
        V->Collection=MPC;
        V->ParameterName=I ? TEXT("Climate") : TEXT("Surface");
        V->ParameterId=MPC->GetParameterId(V->ParameterName);
        FGraph::Bind(Expr,V->ParameterName,V);
    }
    auto* World=NewObject<UMaterialExpressionWorldPosition>(F);
    Add(World,-860,320);
    FGraph::Bind(Expr,TEXT("P"),World);
    const FName Inputs[]={TEXT("Up"),TEXT("Height"),TEXT("Exposure")};
    for (int I=0; I<3; ++I)
    {
        auto* In=NewObject<UMaterialExpressionFunctionInput>(F);
        Add(In,-860,490+I*190);
        In->InputName=Inputs[I];
        In->Id=FGuid::NewGuid();
        In->InputType=FunctionInput_Scalar;
        In->bUsePreviewValueAsDefault=true;
        In->PreviewValue=FVector4f(I==1 ? .4f : 1.f,0,0,0);
        FGraph::Bind(Expr,Inputs[I],In);
    }
    auto* Out=NewObject<UMaterialExpressionFunctionOutput>(F);
    Add(Out,0,0);
    Out->OutputName=*Id;
    Out->Id=FGuid::NewGuid();
    Out->A.Connect(0,Expr);
    F->PostEditChange();
    return Save(F);
}

bool BuildSurface()
{
    const FString Leaf=TEXT("Materials/MPC_DynamicWeather");
    auto* MPC = Exists(Leaf) ? LoadObject<UMaterialParameterCollection>(nullptr,*Name(Leaf)) : nullptr;
    if (!MPC)
    {
        MPC=Create<UMaterialParameterCollection>(Leaf);
        for (FName Key : {FName(TEXT("Surface")),FName(TEXT("Climate")),FName(TEXT("Wind"))})
        {
            auto& V=MPC->VectorParameters.AddDefaulted_GetRef();
            V.ParameterName=Key;
            V.DefaultValue=FLinearColor(0,0,0,0);
        }
        MPC->PostEditChange();
        if (!Save(MPC)) return false;
    }
    if (!Function(MPC,TEXT("Wetness"),TEXT("return Surface.x*saturate(Up+.35)*Exposure;")) ||
        !Function(MPC,TEXT("Snow"),TEXT("return saturate(Surface.z*25)*smoothstep(.3,.84,Up)*Exposure;")) ||
        !Function(MPC,TEXT("Ice"),TEXT("return Surface.w*Exposure*saturate(Up+.35);")) ||
        !Function(MPC,TEXT("Puddle"),TEXT("return Exposure*smoothstep(.94,.999,Up)*saturate(3*(Surface.y-Height+.14*sin(P.x*.014)*sin(P.y*.019)));")) ||
        !Function(MPC,TEXT("Ripple"),TEXT(R"(
float2 grid=P.xy/38;
float2 d=frac(grid)-.5;
float t=frac(Climate.w*2.7+frac(sin(dot(floor(grid),float2(27,55)))*213.4));
float r=length(d)-.44*t;
return normalize(float3(d*exp(-abs(r)*32)*sin(r*85)*saturate(Climate.x*.18)*Exposure*Up*(1-t),1));
)"))) return false;
    const FString Surface=TEXT("Materials/M_DWGround");
    if (Exists(Surface)) return true;
    FGraph G{Create<UMaterial>(Surface)};
    auto Param=[&](FName Key,int Y)
    {
        auto* V=G.Node<UMaterialExpressionCollectionParameter>(-1300,Y);
        V->Collection=MPC;
        V->ParameterName=Key;
        V->ParameterId=MPC->GetParameterId(Key);
        return V;
    };
    auto* State=Param(TEXT("Surface"),-360);
    auto* Climate=Param(TEXT("Climate"),-130);
    auto* World=G.Node<UMaterialExpressionWorldPosition>(-1300,150);
    auto* Normal=G.Node<UMaterialExpressionVertexNormalWS>(-1300,380);
    auto* Open=G.Shelter(World);
    auto Code=[&](const TCHAR* Body,int Y,ECustomMaterialOutputType Output)
    {
        auto* Node=G.Code(Body,-630,Y,Output);
        G.Bind(Node,TEXT("S"),State);
        G.Bind(Node,TEXT("C"),Climate);
        G.Bind(Node,TEXT("P"),World);
        G.Bind(Node,TEXT("N"),Normal);
        G.Bind(Node,TEXT("OpenSky"),Open);
        return Node;
    };
    auto* Data=G.Mat->GetEditorOnlyData();
    Data->BaseColor.Connect(0,Code(TEXT(R"(
float2 grid=abs(frac(P.xy*.002)-.5);
float stripe=smoothstep(.494,.498,max(grid.x,grid.y));
float noise=.5+.5*sin(P.x*.013)*sin(P.y*.012);
float fade=1-smoothstep(6,120,length(fwidth(P.xy)));
float3 base=lerp(float3(.105,.133,.151),float3(.18,.205,.219),lerp(.5,noise,fade))+stripe*.11*fade;
return lerp(base*(1-.55*S.r*OpenSky),float3(.8,.88,.94),saturate(S.b*25)*saturate(N.z)*OpenSky);
)"),-420,CMOT_Float3));
    Data->Roughness.Connect(0,Code(TEXT("return lerp(.79,.065,OpenSky*saturate(S.x*.54+S.w*.4+smoothstep(.28,.72,S.y+.17*sin(P.x*.014)*cos(P.y*.01))*saturate(N.z)));"),0,CMOT_Float1));
    Data->Normal.Connect(0,Code(TEXT(R"(
float2 g=P.xy/44, d=frac(g)-.5;
float t=frac(C.w*2.4+frac(sin(dot(floor(g),float2(19.7,58.5)))*389.2));
float r=length(d)-.45*t;
return normalize(float3(d*exp(-abs(r)*23)*sin(r*64)*saturate(C.x*.19)*(1-t)*OpenSky,1));
)"),370,CMOT_Float3));
    return G.Finish();
}
}
