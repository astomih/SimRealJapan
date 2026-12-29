#include "DWBuilder.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionConstant3Vector.h"

namespace DWAssets
{
bool BuildTransientFX()
{
    const FString Bolt=TEXT("Materials/M_DWBolt");
    if (!Exists(Bolt))
    {
        FGraph G{Create<UMaterial>(Bolt)};
        G.Mat->SetShadingModel(MSM_Unlit);
        G.Mat->bUsedWithInstancedStaticMeshes=true;
        auto* Color=G.Node<UMaterialExpressionConstant3Vector>(-400,0);
        Color->Constant=FLinearColor(125000,145000,210000);
        G.Mat->GetEditorOnlyData()->EmissiveColor.Connect(0,Color);
        if (!G.Finish()) return false;
    }
    const FString Splash=TEXT("Materials/M_DWSplash");
    if (Exists(Splash)) return true;
    FGraph G{Create<UMaterial>(Splash)};
    G.Mat->BlendMode=BLEND_Translucent;
    G.Mat->TwoSided=true;
    G.Mat->bUsedWithInstancedStaticMeshes=true;
    auto* Color=G.Node<UMaterialExpressionConstant3Vector>(-420,-180);
    Color->Constant=FLinearColor(.84,.93,1);
    G.Mat->GetEditorOnlyData()->BaseColor.Connect(0,Color);
    auto* Mask=G.Code(TEXT(R"(
float2 p=UV-.5;
float a=atan2(p.y,p.x);
float edge=.34+.04*cos(a*9);
return .65*exp(-abs(length(p)-edge)*32)*(.55+.45*cos(a*12));
)"),-350,160);
    G.Bind(Mask,TEXT("UV"),G.Node<UMaterialExpressionTextureCoordinate>(-800,0));
    G.Mat->GetEditorOnlyData()->Opacity.Connect(0,Mask);
    return G.Finish();
}
}
