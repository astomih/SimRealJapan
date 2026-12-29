#pragma once
#include "CoreMinimal.h"
#include "MaterialDomain.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionAppendVector.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

namespace DWAssets
{
inline FString Name(const FString& Leaf) { return TEXT("/DynamicWeather/")+Leaf; }
inline bool Exists(const FString& Leaf) { return FPackageName::DoesPackageExist(Name(Leaf)); }

template<class T> T* Create(const FString& Leaf)
{
    const FString PackageName = Name(Leaf);
    auto* Package = CreatePackage(*PackageName);
    Package->FullyLoad();
    return NewObject<T>(Package,*FPackageName::GetShortName(PackageName),RF_Public|RF_Standalone|RF_Transactional);
}

inline bool Save(UObject* Asset)
{
    UPackage* Package = Asset->GetOutermost();
    FAssetRegistryModule::AssetCreated(Asset);
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public|RF_Standalone;
    const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(),FPackageName::GetAssetPackageExtension());
    const bool Ok = UPackage::SavePackage(Package,Asset,*File,Args);
    if (Ok) { UE_LOG(LogTemp,Display,TEXT("DW saved %s"),*Package->GetName()); }
    else UE_LOG(LogTemp,Error,TEXT("DW failed %s"),*Package->GetName());
    return Ok;
}

struct FGraph
{
    UMaterial* Mat;

    template<class T> T* Node(int X,int Y,UClass* Class=T::StaticClass())
    {
        auto* E = NewObject<T>(Mat,Class);
        E->Material = Mat;
        E->MaterialExpressionEditorX = X;
        E->MaterialExpressionEditorY = Y;
        Mat->GetExpressionCollection().AddExpression(E);
        return E;
    }

    UMaterialExpression* Vector(FName Key,FLinearColor Default,int Y)
    {
        auto* Param = Node<UMaterialExpressionVectorParameter>(-1840,Y);
        Param->ParameterName = Key;
        Param->DefaultValue = Default;
        Param->UpdateParameterGuid(true,true);
        auto* V = Node<UMaterialExpressionAppendVector>(-1500,Y);
        V->A.Connect(0,Param);
        V->B.Connect(4,Param);
        return V;
    }

    UMaterialExpression* Texture(UTexture* Asset,int Y)
    {
        auto* T = Node<UMaterialExpressionTextureObject>(-1220,Y);
        T->Texture = Asset;
        T->SamplerType = SAMPLERTYPE_LinearColor;
        return T;
    }

    UMaterialExpressionCustom* Code(const TCHAR* Body,int X,int Y,ECustomMaterialOutputType Output=CMOT_Float1)
    {
        auto* E = Node<UMaterialExpressionCustom>(X,Y);
        E->Inputs.Reset();
        E->Code = Body;
        E->OutputType = Output;
        return E;
    }

    static void Bind(UMaterialExpressionCustom* Expr,FName Key,UMaterialExpression* Input,int Index=0)
    {
        FCustomInput& Arg = Expr->Inputs.AddDefaulted_GetRef();
        Arg.InputName = Key;
        Arg.Input.Connect(Index,Input);
    }

    UMaterialExpression* RoofTexture()
    {
        auto* Depth=Node<UMaterialExpressionTextureObjectParameter>(-1770,1020);
        Depth->ParameterName=TEXT("RoofDepth");
        Depth->Texture=LoadObject<UTexture2D>(nullptr,TEXT("/DynamicWeather/Textures/T_WeatherMap.T_WeatherMap"));
        Depth->SamplerType=SAMPLERTYPE_LinearColor;
        Depth->UpdateParameterGuid(true,true);
        return Depth;
    }

    UMaterialExpression* Shelter(UMaterialExpression* World)
    {
        auto* Depth=RoofTexture();
        auto* Mask=Code(TEXT(R"(
if(Grid.w<=0) return 1;
float2 uv=(Point.xy-Grid.xy)/Grid.w+.5;
float2 edge=min(uv,1-uv);
if(min(edge.x,edge.y)<=0) return 1;
float depth=Roof.SampleLevel(RoofSampler,uv,0).r;
float below=Grid.z-Point.z-depth;
return depth<=0 ? 1 : 1-smoothstep(4,12,below);
)"),-980,730);
        Bind(Mask,TEXT("Point"),World);
        Bind(Mask,TEXT("Roof"),Depth);
        Bind(Mask,TEXT("Grid"),Vector(TEXT("RoofGrid"),FLinearColor(0,0,0,0),750));
        return Mask;
    }

    bool Finish()
    {
        Mat->PreEditChange(nullptr);
        Mat->PostEditChange();
        return Save(Mat);
    }
};
}
