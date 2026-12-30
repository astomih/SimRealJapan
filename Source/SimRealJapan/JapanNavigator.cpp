#include "JapanNavigator.h"

#include "Cesium3DTileset.h"
#include <Cesium3DTilesSelection/Tileset.h>
#include "CesiumGeoreference.h"
#include "CesiumIonServer.h"
#include "JapanPhotoOverlay.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PawnMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RideGameMode.h"
#include "TimerManager.h"
#include "WaterActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogMunicipality,Log,All);

namespace
{
constexpr auto PlateauTerrain = TEXT("https://tile.plateauview.mlit.go.jp/terrain/layer.json");

int32 AutomaticBuildingCacheMiB()
{
    // Cesium のサイズはタイルの推定値。描画用リソースと他のアセットにも余裕を残す。
    FTextureMemoryStats Memory;
    RHIGetTextureMemoryStats(Memory);
    constexpr double BytesPerGiB = 1024.*1024.*1024.;
    const int32 VideoGiB = FMath::RoundToInt(Memory.DedicatedVideoMemory / BytesPerGiB);
    const uint32 SystemGiB = FPlatformMemory::GetConstants().TotalPhysicalGB;
    if (VideoGiB < 8 || SystemGiB < 16) return 256;
    if (VideoGiB < 12 || SystemGiB < 24) return 2048;
    if (VideoGiB < 16 || SystemGiB < 32) return 4096;
    return 6144;
}

uint32 ResolveAssetID(int64 Value)
{
    // Cesium for Unreal converts tileset IDs to uint32 before calling Cesium Native.
    if (Value >= 0 && Value <= MAX_uint32) return static_cast<uint32>(Value);
    UE_LOG(LogMunicipality,Warning,TEXT("Invalid ion asset ID. Using the direct provider for this layer."));
    return 0;
}

bool ReadIonToken(const FString& File, FString& Token)
{
    if (File.IsEmpty()) return false;
    const FString Path = FPaths::IsRelative(File) ? FPaths::ProjectDir()/File : File;
    const int64 Size = IFileManager::Get().FileSize(*Path);
    if (Size <= 0 || Size > 16384 || !FFileHelper::LoadFileToString(Token,*Path)) return false;
    Token.TrimStartAndEndInline();
    if (Token.IsEmpty()) return false;
    for (const TCHAR Ch : Token)
        if (Ch < 33 || Ch > 126 || Ch == '"' || Ch == '\'') return false;
    return true;
}

void SetIonSource(ACesium3DTileset& Layer,UCesiumIonServer* Server,uint32 AssetID)
{
    // Use a session-only server, never the project's serialized CesiumIonSaaS asset.
    Layer.SetCesiumIonServer(Server);
    Layer.SetIonAccessToken(FString());
    Layer.SetIonAssetID(AssetID);
    Layer.ShowCreditsOnScreen = true;
    Layer.SetTilesetSource(ETilesetSource::FromCesiumIon);
}
}

void UJapanNavigator::BeginPlay()
{
    Super::BeginPlay();
    OnCesium3DTilesetLoadFailure.AddUObject(this,&UJapanNavigator::OnFailure);
    if (BuildingCacheMiB == 0) BuildingCacheMiB = AutomaticBuildingCacheMiB();
    InitializeIon();
    GetWorld()->GetTimerManager().SetTimerForNextTick(this,&UJapanNavigator::Startup);
}

void UJapanNavigator::InitializeIon()
{
    if (!bUseCesiumIon && !FParse::Param(FCommandLine::Get(),TEXT("UseCesiumIon"))) return;
    FString Token;
    if (!ReadIonToken(IonTokenFile,Token))
    {
        UE_LOG(LogMunicipality,Warning,TEXT("Cesium ion token file missing, unreadable or invalid. Using direct providers."));
        return;
    }
    ActiveIonBuildings = ResolveAssetID(IonBuildingsAssetID);
    ActiveIonTerrain = ResolveAssetID(IonTerrainAssetID);
    ActiveIonImagery = ResolveAssetID(IonImageryAssetID);
    if (!ActiveIonBuildings && !ActiveIonTerrain && !ActiveIonImagery) return;
    IonServer = NewObject<UCesiumIonServer>(GetTransientPackage(),NAME_None,RF_Transient);
    IonServer->DefaultIonAccessToken = MoveTemp(Token);
    if (ActiveIonImagery)
        OnCesiumRasterOverlayLoadFailure.AddUObject(this,&UJapanNavigator::OnImageryFailure);
    if (UsesIonBuildings())
    {
        FindBuildings();
        if (Buildings.IsValid()) ApplyBuildings();
    }
    UE_LOG(LogMunicipality,Log,TEXT("Cesium ion assets (0 = direct): buildings %u, terrain %u, imagery %u"),
        ActiveIonBuildings,ActiveIonTerrain,ActiveIonImagery);
}

void UJapanNavigator::Startup()
{
    FString Code;
    if (FParse::Value(FCommandLine::Get(),TEXT("Municipality="),Code))
    {
        for (const auto& Place : Places()) if (Place.Code == Code) { Navigate(Place); return; }
        UE_LOG(LogMunicipality,Warning,TEXT("Unknown municipality code %s"),*Code);
    }
    else if (!StartupMunicipality.IsEmpty())
    {
        if (GoToMunicipality(StartupPrefecture,StartupMunicipality)) return;
        UE_LOG(LogMunicipality,Warning,TEXT("Startup location: %s"),*Error);
    }
    if (UGameplayStatics::GetCurrentLevelName(this) == TEXT("TokyoStation")) ReturnToTokyo();
}

void UJapanNavigator::EndPlay(const EEndPlayReason::Type Reason)
{
    ++RequestId;
    OnCesium3DTilesetLoadFailure.RemoveAll(this);
    OnCesiumRasterOverlayLoadFailure.RemoveAll(this);
    if (IonServer) IonServer->DefaultIonAccessToken.Reset();
    IonServer = nullptr;
    Super::EndPlay(Reason);
}

void UJapanNavigator::HideLocalScene()
{
    auto Hide = [this](AActor* Actor)
    {
        if (LocalScene.ContainsByPredicate([Actor](const FVisibility& V){ return V.Actor.Get()==Actor; })) return;
        LocalScene.Add({Actor,Actor->IsHidden(),Actor->GetActorEnableCollision()});
        Actor->SetActorHiddenInGame(true);
        Actor->SetActorEnableCollision(false);
    };
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
    {
        const UStaticMesh* Mesh = It->GetStaticMeshComponent()->GetStaticMesh();
        if (!Mesh) continue;
        if (Mesh->GetName()==TEXT("TokyoLand") || Mesh->GetName()==TEXT("TokyoWater") ||
            (Mesh->GetName()==TEXT("Plane") && It->GetActorLocation().Equals(FVector(100000,375000,-3000),1.)))
            Hide(*It);
    }
    for (TActorIterator<AWaterActor> It(GetWorld()); It; ++It) Hide(*It);
}

void UJapanNavigator::RefreshStatus()
{
    if (bTerrainError) Status = TEXT("地形を取得できません");
    else if (bBuildingError) Status = TEXT("建物を取得できません");
    else if (UsesIonBuildings()) Status = TEXT("Cesium ion  3D Tiles");
    else if (ActiveLod) Status = FString::Printf(TEXT("PLATEAU  LOD%d"),ActiveLod);
    else Status = TEXT("地形・航空写真のみ");
}

FString UJapanNavigator::MapCredits() const
{
    FString Sources = TEXT("出典");
    if (ActiveIonBuildings || ActiveIonTerrain || ActiveIonImagery) Sources += TEXT("  Cesium ion");
    if (!ActiveIonTerrain || (!UsesIonBuildings() && ActiveLod)) Sources += TEXT("  国土交通省 PLATEAU");
    if (!ActiveIonImagery) Sources += TEXT("  国土地理院");
    return Sources;
}

bool UJapanNavigator::GroundAt(const FVector& Meters, double& OutHeight) const
{
    if (!Landscape.IsValid() || bSamplingGround) return false;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(RideGround),true);
    if (Buildings.IsValid()) Params.AddIgnoredActor(Buildings.Get());
    FHitResult Hit;
    const FVector Top(Meters.X*100.,Meters.Y*100.,450000.);
    if (!GetWorld()->LineTraceSingleByChannel(Hit,Top,Top-FVector(0,0,900000.),ECC_Visibility,Params)
        || Hit.GetActor()!=Landscape.Get()) return false;
    OutHeight = Hit.ImpactPoint.Z * .01;
    return true;
}

void UJapanNavigator::FindBuildings()
{
    if (Buildings.IsValid()) return;
    // Pick only the authored Tokyo layer or an explicitly tagged URL layer.
    for (TActorIterator<ACesium3DTileset> It(GetWorld()); It; ++It)
    {
        if (It->GetTilesetSource()==ETilesetSource::FromUrl &&
            (It->ActorHasTag(TEXT("MunicipalityBuildings")) ||
             It->GetUrl().StartsWith(TEXT("https://plateau.geospatial.jp/main/data/3d-tiles/bldg/13100_tokyo/13101_chiyoda-ku/"))))
        {
            Buildings = *It;
            HomeUrl = It->GetUrl();
            break;
        }
    }
}

ACesium3DTileset* UJapanNavigator::SpawnLayer(const FString& URL,uint32 AssetID,double ErrorPixels)
{
    // Cesium starts loading in OnConstruction. Configure the source first.
    FActorSpawnParameters Params;
    Params.bDeferConstruction = true;
    Params.ObjectFlags = RF_Transient;
    auto* Layer = GetWorld()->SpawnActor<ACesium3DTileset>(Params);
    if (!Layer) return nullptr;
    Layer->SetGeoreference(Geo.Get());
    Layer->SetMaximumScreenSpaceError(ErrorPixels);
    if (AssetID) SetIonSource(*Layer,IonServer,AssetID);
    else
    {
        Layer->SetTilesetSource(ETilesetSource::FromUrl);
        Layer->SetUrl(URL);
    }
    Layer->FinishSpawning(FTransform::Identity);
    return Layer;
}

void UJapanNavigator::SetTileBudget(ACesium3DTileset* Layer, int32 Retries)
{
    if (TileBudgetMs <= 0. || !IsValid(Layer) || Layer->SuspendUpdate) return;
    if (auto* Tileset = Layer->GetTileset())
    {
        auto& Options = Tileset->getOptions();
        Options.mainThreadLoadingTimeLimit = TileBudgetMs;
        Options.tileCacheUnloadTimeLimit = TileBudgetMs;
    }
    else if (Retries > 0)
    {
        // URL 変更後は Cesium の次の Tick でタイルセットが再生成される。
        TWeakObjectPtr<ACesium3DTileset> WeakLayer(Layer);
        GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
            [this,WeakLayer,Retries]() { SetTileBudget(WeakLayer.Get(),Retries-1); }));
    }
}

void UJapanNavigator::ApplyBuildings()
{
    const bool Visible = UsesIonBuildings() || !bExploring || ActiveLod != 0;
    const FString DirectURL = bExploring ? Current.BuildingsUrl(ActiveLod) : HomeUrl;
    if (!Buildings.IsValid() && Visible && bExploring)
    {
        Buildings = SpawnLayer(DirectURL,ActiveIonBuildings,8.);
        bNewBuildings = true;
    }
    if (!Buildings.IsValid())
    {
        bBuildingError = Visible;
        return;
    }
    if (BuildingCacheMiB > 0) Buildings->MaximumCachedBytes = int64(BuildingCacheMiB) << 20;
    Buildings->MaximumSimultaneousTileLoads = FMath::Max(1,BuildingLoads);
    Buildings->PreloadSiblings = bPreloadBuildingSiblings;
    Buildings->SuspendUpdate = !Visible;
    Buildings->SetActorHiddenInGame(!Visible);
    Buildings->SetActorEnableCollision(Visible);
    if (UsesIonBuildings()) SetIonSource(*Buildings,IonServer,ActiveIonBuildings);
    else
    {
        Buildings->SetTilesetSource(ETilesetSource::FromUrl);
        if (Visible) Buildings->SetUrl(DirectURL);
    }
    if (Visible) SetTileBudget(Buildings.Get());
}

void UJapanNavigator::AttachImagery()
{
    UCesiumRasterOverlay* Photo;
    if (ActiveIonImagery)
    {
        auto* Overlay = NewObject<UJapanIonPhotoOverlay>(Landscape.Get(),NAME_None,RF_Transient);
        Overlay->CesiumIonServer = IonServer;
        Overlay->IonAssetID = ActiveIonImagery;
        Photo = Overlay;
    }
    else Photo = NewObject<UJapanPhotoOverlay>(Landscape.Get(),NAME_None,RF_Transient);
    Imagery = Photo;
    Photo->SetMaximumScreenSpaceError(1.35);
    Landscape->AddInstanceComponent(Photo);
    Photo->RegisterComponent();
    Photo->Activate(true);
}

void UJapanNavigator::OnImageryFailure(const FCesiumRasterOverlayLoadFailureDetails& Details)
{
    if (!bExploring || !ActiveIonImagery || !Landscape.IsValid() || !Imagery.IsValid() || Details.Overlay!=Imagery) return;
    UE_LOG(LogMunicipality,Warning,TEXT("ion imagery failed (HTTP %d). Using GSI."),Details.HttpStatusCode);
    ActiveIonImagery = 0;
    Imagery->DestroyComponent();
    AttachImagery();
}

void UJapanNavigator::OnFailure(const FCesium3DTilesetLoadFailureDetails& Details)
{
    if (!Details.Tileset.IsValid()) return;
    if (Details.Tileset==Buildings && UsesIonBuildings())
    {
        UE_LOG(LogMunicipality,Warning,TEXT("ion buildings failed (HTTP %d). Using PLATEAU."),Details.HttpStatusCode);
        ActiveIonBuildings = 0;
        ApplyBuildings();
    }
    else if (!bExploring) return;
    else if (Details.Tileset==Landscape && ActiveIonTerrain)
    {
        UE_LOG(LogMunicipality,Warning,TEXT("ion terrain failed (HTTP %d). Using PLATEAU."),Details.HttpStatusCode);
        ActiveIonTerrain = 0;
        Landscape->SetTilesetSource(ETilesetSource::FromUrl);
        Landscape->SetUrl(PlateauTerrain);
        SetTileBudget(Landscape.Get());
        SampleGround();
    }
    else if (Details.Type==ECesium3DTilesetLoadType::CesiumIon) return;
    else if (Details.Tileset==Landscape)
    {
        bTerrainError = true;
        bSamplingGround = false;
    }
    else if (Details.Tileset==Buildings && ActiveLod)
    {
        if (ActiveLod == 2)
        {
            ActiveLod = 1;
            ApplyBuildings();
        }
        else bBuildingError = true;
    }
    else return;
    if (bExploring) RefreshStatus();
}

void UJapanNavigator::SampleGround()
{
    const int32 Ticket = ++RequestId;
    bSamplingGround = true;
    Landscape->SampleHeightMostDetailed({FVector(Current.Longitude,Current.Latitude,0.)},
        FCesiumSampleHeightMostDetailedCallback::CreateWeakLambda(this,
        [this,Ticket](ACesium3DTileset*,const TArray<FCesiumSampleHeightResult>& Heights,const TArray<FString>&)
        {
            if (Ticket!=RequestId || !Geo.IsValid()) return;
            bSamplingGround = false;
            if (Heights.IsEmpty() || !Heights[0].SampleSuccess) return;
            const double H = Heights[0].LongitudeLatitudeHeight.Z;
            if (FMath::IsFinite(H) && H >= -100. && H <= 4000.)
            {
                Geo->SetOriginLongitudeLatitudeHeight(FVector(Current.Longitude,Current.Latitude,H));
                UE_LOG(LogMunicipality,Log,TEXT("Ground %s %.2f m ellipsoid"),*Current.Code,H);
            }
        }));
}

bool UJapanNavigator::Navigate(const FJapanPlace& Place)
{
    auto* PC = Cast<ARideController>(GetOwner());
    if (!PC || !PC->GetPawn()) { Error = TEXT("自由視点を利用できません"); return false; }
    if (!bExploring)
    {
        FindBuildings();
        if (Buildings.IsValid()) Geo = Buildings->GetGeoreference().Get();
        if (!Geo.IsValid()) Geo = ACesiumGeoreference::GetDefaultGeoreference(GetWorld());
        if (!Geo.IsValid()) { Error = TEXT("CesiumGeoreference が見つかりません"); return false; }
        HomeLLH = Geo->GetOriginLongitudeLatitudeHeight();
        HomePose = PC->GetPawn()->GetActorTransform();
        HomeControl = PC->GetControlRotation();
        bNewBuildings = !Buildings.IsValid();
    }
    if (!Geo.IsValid()) return false;
    PC->Leave();
    bOpen = false;
    bExploring = true;
    Current = Place;
    Error.Reset();
    HideLocalScene();
    bTerrainError = bBuildingError = false;
    ActiveLod = Place.LOD;
    Geo->SetOriginLongitudeLatitudeHeight(FVector(Place.Longitude,Place.Latitude,36.));
    ApplyBuildings();
    if (!Landscape.IsValid())
    {
        Landscape = SpawnLayer(PlateauTerrain,ActiveIonTerrain,3.);
        if (Landscape.IsValid())
        {
            SetTileBudget(Landscape.Get());
            AttachImagery();
        }
    }
    if (Landscape.IsValid()) SampleGround();
    else bTerrainError = true;
    const FVector Eye(-39000.,60000.,62000.);
    if (auto* Move = PC->GetPawn()->GetMovementComponent()) Move->StopMovementImmediately();
    PC->GetPawn()->SetActorLocation(Eye,false,nullptr,ETeleportType::TeleportPhysics);
    PC->SetControlRotation((-Eye).Rotation());
    RefreshStatus();
    UE_LOG(LogMunicipality,Log,TEXT("Selected %s %s%s %.7f, %.7f %s"),*Place.Code,*Place.Prefecture,
        *Place.Municipality,Place.Latitude,Place.Longitude,*Status);
    return true;
}

void UJapanNavigator::ReturnToTokyo()
{
    if (!GoToMunicipality(TEXT("東京都"),TEXT("千代田区")))
        UE_LOG(LogMunicipality,Warning,TEXT("Tokyo location: %s"),*Error);
}

void UJapanNavigator::RestoreLocalScene()
{
    bOpen = false;
    if (auto* PC = Cast<ARideController>(GetOwner()))
    {
        PC->Leave();
        if (bExploring && PC->GetPawn())
        {
            if (auto* Move = PC->GetPawn()->GetMovementComponent()) Move->StopMovementImmediately();
            PC->GetPawn()->SetActorTransform(HomePose,false,nullptr,ETeleportType::TeleportPhysics);
            PC->SetControlRotation(HomeControl);
        }
    }
    if (!bExploring) return;
    ++RequestId;
    bExploring = false;
    bSamplingGround = false;
    if (Landscape.IsValid()) Landscape->Destroy();
    Landscape.Reset();
    Imagery.Reset();
    if (Geo.IsValid()) Geo->SetOriginLongitudeLatitudeHeight(HomeLLH);
    if (Buildings.IsValid())
    {
        if (bNewBuildings) Buildings->Destroy();
        else ApplyBuildings();
    }
    if (bNewBuildings || !UsesIonBuildings()) Buildings.Reset();
    for (const FVisibility& V : LocalScene)
    {
        if (!V.Actor.IsValid()) continue;
        V.Actor->SetActorHiddenInGame(V.Hidden);
        V.Actor->SetActorEnableCollision(V.Collision);
    }
    LocalScene.Reset();
    Current = {};
    Status.Reset();
}
