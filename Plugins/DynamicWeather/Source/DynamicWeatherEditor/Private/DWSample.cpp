#include "DWBuilder.h"
#include "DynamicWeatherActor.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerStart.h"

namespace DWAssets
{
bool BuildSample()
{
    const FString Leaf = TEXT("Maps/WeatherLab");
    if (Exists(Leaf)) return true;
    const FString Path = Name(Leaf);
    UPackage* Package = CreatePackage(*Path);
    Package->FullyLoad();
    UWorld* World = UWorld::CreateWorld(EWorldType::Editor,false,TEXT("WeatherLab"),Package);
    if (!World) return false;
    const auto* Weather = World->SpawnActor<ADynamicWeatherActor>();
    World->SpawnActor<APlayerStart>(FVector(0,0,230),FRotator(11,0,0));
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Ground = LoadObject<UMaterialInterface>(nullptr,TEXT("/DynamicWeather/Materials/M_DWGround.M_DWGround"));
    auto Block = [&](FVector P,FVector Size,bool bBindWeather=true)
    {
        auto* A = World->SpawnActor<AStaticMeshActor>(P*DW::CmPerM,FRotator::ZeroRotator);
        auto* C = A->GetStaticMeshComponent();
        C->SetStaticMesh(Cube);
        C->SetWorldScale3D(Size);
        if (Ground) C->SetMaterial(0,Ground);
        if (bBindWeather) C->ComponentTags.AddUnique(TEXT("WeatherSurface"));
    };
    // 単一の巨大なメッシュでは深度がずれるため、路面と同じスケールで敷き詰める。
    constexpr double TileM=40000.;
    constexpr int HalfGrid=4;
    for (int X=-HalfGrid; X<=HalfGrid; ++X)
        for (int Y=-HalfGrid; Y<=HalfGrid; ++Y)
            Block(FVector(X*TileM,Y*TileM,-1),FVector(TileM,TileM,2),X==0 && Y==0);
    Block(FVector(11,10,5),FVector(23,9,.45));
    for (int X=1; X<=21; X+=4)
        for (int Y : {6,14}) Block(FVector(X,Y,2.5),FVector(.55,.55,5));
    // 高架と短いトンネル。入口と屋根の高さを自動テストでも参照する。
    Block(FVector(-24,-18,6),FVector(22,10,.8));
    Block(FVector(-24,-18,3),FVector(1,6,6));
    Block(FVector(-25,14,4.8),FVector(21,10,.6));
    for (int Y : {9,19}) Block(FVector(-25,Y,2.25),FVector(21,.5,4.5));
    for (int K=0; K<32; ++K)
    {
        const double Height=3.+(K*7)%19;
        Block(FVector(70+K%3*12,(K-16)*8,Height/2.),FVector(5,5,Height));
    }
    World->SetFlags(RF_Public|RF_Standalone);
    FAssetRegistryModule::AssetCreated(World);
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public|RF_Standalone;
    const FString File = FPackageName::LongPackageNameToFilename(Path,FPackageName::GetMapPackageExtension());
    const bool Ok = Weather && UPackage::SavePackage(Package,World,*File,Args);
    World->DestroyWorld(false);
    return Ok;
}
}
