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

    bool Finish()
    {
        Mat->PreEditChange(nullptr);
        Mat->PostEditChange();
        return Save(Mat);
    }
};
}
