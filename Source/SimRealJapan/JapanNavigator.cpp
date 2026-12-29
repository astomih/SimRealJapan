#include "JapanNavigator.h"

#include "Cesium3DTileset.h"
#include "CesiumGeoreference.h"
#include "JapanPhotoOverlay.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PawnMovementComponent.h"
#include "RideGameMode.h"
#include "TimerManager.h"
#include "WaterActor.h"

DEFINE_LOG_CATEGORY_STATIC(LogMunicipality,Log,All);

void UJapanNavigator::BeginPlay()
{
    Super::BeginPlay();
    OnCesium3DTilesetLoadFailure.AddUObject(this,&UJapanNavigator::OnFailure);
    if (!StartupMunicipality.IsEmpty() || FParse::Value(FCommandLine::Get(),TEXT("Municipality="),StartupMunicipality))
        GetWorld()->GetTimerManager().SetTimerForNextTick(this,&UJapanNavigator::Startup);
}

void UJapanNavigator::Startup()
{
    FString Code;
    if (FParse::Value(FCommandLine::Get(),TEXT("Municipality="),Code))
    {
        for (const auto& Place : Places()) if (Place.Code == Code) { Navigate(Place); return; }
        UE_LOG(LogMunicipality,Warning,TEXT("Unknown municipality code %s"),*Code);
    }
    else if (!GoToMunicipality(StartupPrefecture,StartupMunicipality))
        UE_LOG(LogMunicipality,Warning,TEXT("Startup location: %s"),*Error);
}

void UJapanNavigator::EndPlay(const EEndPlayReason::Type Reason)
{
    ++RequestId;
    OnCesium3DTilesetLoadFailure.RemoveAll(this);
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
    else if (ActiveLod) Status = FString::Printf(TEXT("PLATEAU  LOD%d"),ActiveLod);
    else Status = TEXT("地形・航空写真のみ");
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

void UJapanNavigator::OnFailure(const FCesium3DTilesetLoadFailureDetails& Details)
{
    if (!bExploring || !Details.Tileset.IsValid()) return;
    if (Details.Tileset == Landscape) bTerrainError = true;
    else if (Details.Tileset == Buildings && ActiveLod)
    {
        if (ActiveLod == 2)
        {
            ActiveLod = 1;
            Buildings->SetUrl(Current.BuildingsUrl(ActiveLod));
        }
        else bBuildingError = true;
    }
    else return;
    UE_LOG(LogMunicipality,Warning,TEXT("Load failure for %s, HTTP %d"),*Current.Code,Details.HttpStatusCode);
    RefreshStatus();
}

bool UJapanNavigator::Navigate(const FJapanPlace& Place)
{
    auto* PC = Cast<ARideController>(GetOwner());
    if (!PC || !PC->GetPawn()) { Error = TEXT("自由視点を利用できません"); return false; }
    UWorld* World = GetWorld();
    if (!bExploring)
    {
        // Reuse only the authored PLATEAU tileset. Other Cesium layers keep their own sources.
        for (TActorIterator<ACesium3DTileset> It(World); It; ++It)
        {
            if (It->GetTilesetSource()==ETilesetSource::FromUrl &&
                (It->ActorHasTag(TEXT("MunicipalityBuildings")) ||
                 It->GetUrl().StartsWith(TEXT("https://plateau.geospatial.jp/main/data/3d-tiles/bldg/13100_tokyo/13101_chiyoda-ku/"))))
            {
                Buildings = *It;
                break;
            }
        }
        if (Buildings.IsValid()) Geo = Buildings->GetGeoreference().Get();
        if (!Geo.IsValid()) Geo = ACesiumGeoreference::GetDefaultGeoreference(World);
        if (!Geo.IsValid()) { Error = TEXT("CesiumGeoreference が見つかりません"); return false; }
        HomeLLH = Geo->GetOriginLongitudeLatitudeHeight();
        HomePose = PC->GetPawn()->GetActorTransform();
        HomeControl = PC->GetControlRotation();
        HomeUrl = Buildings.IsValid() ? Buildings->GetUrl() : FString();
        bNewBuildings = !Buildings.IsValid();
    }
    if (!Geo.IsValid()) return false;
    PC->Leave();
    bOpen = false;
    bExploring = true;
    Current = Place;
    Error.Reset();
    const int32 Ticket = ++RequestId;
    HideLocalScene();
    bTerrainError = bBuildingError = false;
    ActiveLod = Place.LOD;
    Geo->SetOriginLongitudeLatitudeHeight(FVector(Place.Longitude,Place.Latitude,36.));
    auto SpawnLayer = [this,World](const FString& URL, double ErrorPixels)
    {
        auto* Layer = World->SpawnActor<ACesium3DTileset>();
        if (!Layer) return Layer;
        Layer->SetGeoreference(Geo.Get());
        Layer->SetTilesetSource(ETilesetSource::FromUrl);
        Layer->SetUrl(URL);
        Layer->SetMaximumScreenSpaceError(ErrorPixels);
        return Layer;
    };
    if (!Buildings.IsValid() && ActiveLod)
    {
        Buildings = SpawnLayer(Place.BuildingsUrl(ActiveLod),8.);
        bNewBuildings = true;
    }
    if (Buildings.IsValid())
    {
        Buildings->SuspendUpdate = !ActiveLod;
        Buildings->SetActorHiddenInGame(!ActiveLod);
        Buildings->SetActorEnableCollision(ActiveLod != 0);
        if (ActiveLod) Buildings->SetUrl(Place.BuildingsUrl(ActiveLod));
    }
    else bBuildingError = ActiveLod != 0;

    if (!Landscape.IsValid())
    {
        Landscape = SpawnLayer(TEXT("https://tile.plateauview.mlit.go.jp/terrain/layer.json"),3.);
        if (Landscape.IsValid())
        {
            auto* Photo = NewObject<UJapanPhotoOverlay>(Landscape.Get());
            Photo->SetMaximumScreenSpaceError(1.35);
            Landscape->AddInstanceComponent(Photo);
            Photo->RegisterComponent();
            Photo->Activate(true);
        }
    }
    if (Landscape.IsValid())
    {
        bSamplingGround = true;
        Landscape->SampleHeightMostDetailed({FVector(Place.Longitude,Place.Latitude,0.)},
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
    if (Geo.IsValid()) Geo->SetOriginLongitudeLatitudeHeight(HomeLLH);
    if (Buildings.IsValid())
    {
        if (bNewBuildings) Buildings->Destroy();
        else
        {
            Buildings->SetUrl(HomeUrl);
            Buildings->SuspendUpdate = false;
            Buildings->SetActorHiddenInGame(false);
            Buildings->SetActorEnableCollision(true);
        }
    }
    Buildings.Reset();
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
