#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JapanNavigator.generated.h"

class ACesium3DTileset;
class ACesiumGeoreference;
class UCesiumIonServer;
class UCesiumRasterOverlay;
struct FCesium3DTilesetLoadFailureDetails;
struct FCesiumRasterOverlayLoadFailureDetails;

USTRUCT(BlueprintType)
struct FJapanPlace
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) FString Code;
    UPROPERTY(BlueprintReadOnly) FString Prefecture;
    UPROPERTY(BlueprintReadOnly) FString Municipality;
    UPROPERTY(BlueprintReadOnly) double Latitude = 0;
    UPROPERTY(BlueprintReadOnly) double Longitude = 0;
    UPROPERTY(BlueprintReadOnly) FString LayerCode;
    UPROPERTY(BlueprintReadOnly) int32 LOD = 0;
    FString BuildingsUrl(int32 Level) const;
};

UCLASS(Config=Game, BlueprintType)
class SIMREALJAPAN_API UJapanNavigator : public UActorComponent
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UFUNCTION(BlueprintPure, Category="Japan")
    static bool FindMunicipality(const FString& Prefecture, const FString& Municipality, FJapanPlace& Result);

    UFUNCTION(BlueprintCallable, Category="Japan")
    bool GoToMunicipality(const FString& Prefecture, const FString& Municipality);

    UFUNCTION(BlueprintCallable, Category="Japan")
    void ReturnToTokyo();
    void RestoreLocalScene();

    UPROPERTY(BlueprintReadOnly, Category="Japan") FJapanPlace Current;
    UPROPERTY(BlueprintReadOnly, Category="Japan") FString Status;
    UPROPERTY(BlueprintReadOnly, Category="Japan") bool bExploring = false;
    static const TArray<FJapanPlace>& Places();
    bool Navigate(const FJapanPlace& Place);
    bool GroundAt(const FVector& Meters, double& OutHeight) const;
    bool UsesIonBuildings() const { return ActiveIonBuildings != 0; }
    FString MapCredits() const;
    bool bSamplingGround = false;
    void Open();
    void Move(int32 Direction);
    void ChangeColumn();
    void ToggleFilter();
    const FJapanPlace* Highlighted() const;
    bool bOpen = false;
    bool bCities = false;
    bool bFilter = false;
    int32 PrefIndex = 0;
    int32 CityIndex = 0;
    TArray<FString> Prefectures;
    TArray<int32> CityRows;
    FString Error;

private:
    UPROPERTY(Config) FString StartupPrefecture;
    UPROPERTY(Config) FString StartupMunicipality;
    UPROPERTY(Config) int32 BuildingCacheMiB = 0;
    UPROPERTY(Config) int32 BuildingLoads = 10;
    UPROPERTY(Config) bool bPreloadBuildingSiblings = false;
    UPROPERTY(Config) double TileBudgetMs = 1.5;
    UPROPERTY(Config) bool bUseCesiumIon = false;
    UPROPERTY(Config) FString IonTokenFile;
    UPROPERTY(Config) int64 IonBuildingsAssetID = 0;
    UPROPERTY(Config) int64 IonTerrainAssetID = 0;
    UPROPERTY(Config) int64 IonImageryAssetID = 0;
    UPROPERTY(Transient) TObjectPtr<UCesiumIonServer> IonServer;
    uint32 ActiveIonBuildings = 0, ActiveIonTerrain = 0, ActiveIonImagery = 0;
    TWeakObjectPtr<UCesiumRasterOverlay> Imagery;
    TWeakObjectPtr<ACesiumGeoreference> Geo;
    TWeakObjectPtr<ACesium3DTileset> Buildings, Landscape;
    struct FVisibility { TWeakObjectPtr<AActor> Actor; bool Hidden, Collision; };
    TArray<FVisibility> LocalScene;
    FVector HomeLLH = FVector::ZeroVector;
    FTransform HomePose;
    FRotator HomeControl;
    FString HomeUrl;
    int32 RequestId = 0;
    bool bNewBuildings = false;
    bool bTerrainError = false;
    bool bBuildingError = false;
    int32 ActiveLod = 0;
    void RebuildRows();
    void HideLocalScene();
    void RefreshStatus();
    void OnFailure(const FCesium3DTilesetLoadFailureDetails& Details);
    void OnImageryFailure(const FCesiumRasterOverlayLoadFailureDetails& Details);
    void InitializeIon();
    void FindBuildings();
    ACesium3DTileset* SpawnLayer(const FString& URL, uint32 AssetID, double ErrorPixels);
    void ApplyBuildings();
    void SetTileBudget(ACesium3DTileset* Layer, int32 Retries = 3);
    void AttachImagery();
    void SampleGround();
    void Startup();
};
