#include "JapanNavigator.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Cesium3DTileset.h"
#include "CesiumGeoreference.h"
#include "CesiumIonServer.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "RideGameMode.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJapanCatalogTest,"SimRealJapan.Locations.Catalog",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FJapanCatalogTest::RunTest(const FString&)
{
    TSet<FString> Prefs,Codes;
    for (const auto& Row : UJapanNavigator::Places())
    {
        Prefs.Add(Row.Prefecture);
        Codes.Add(Row.Code);
        TestTrue(TEXT("Valid selection"),Row.Code.Len()==5 && (Row.LOD == 0 || Row.LOD == 1 || Row.LOD == 2));
    }
    TestEqual(TEXT("Prefectures"),Prefs.Num(),47);
    TestEqual(TEXT("Unique municipality codes"),Codes.Num(),UJapanNavigator::Places().Num());
    TestTrue(TEXT("Nationwide"),Codes.Num() >= 1900);
    FJapanPlace Place;
    TestTrue(TEXT("Leading zero"),UJapanNavigator::FindMunicipality(TEXT("北海道"),TEXT("札幌市 中央区"),Place) && Place.Code==TEXT("01101"));
    TestTrue(TEXT("Reorganised wards"),UJapanNavigator::FindMunicipality(TEXT("静岡県"),TEXT("浜松市中央区"),Place) && Place.Code==TEXT("22138"));
    TestFalse(TEXT("Ambiguous ward"),UJapanNavigator::FindMunicipality(TEXT("神奈川県"),TEXT("中原区以外の区"),Place));
    TestFalse(TEXT("Ambiguous ward name"),UJapanNavigator::FindMunicipality(TEXT("神奈川県"),TEXT("南区"),Place));
    TestTrue(TEXT("City composite"),UJapanNavigator::FindMunicipality(TEXT("大阪府"),TEXT("大阪市"),Place)
        && Place.BuildingsUrl(Place.LOD).Contains(TEXT("27100-bldg")));
    return true;
}

class FLocationSteps : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Player;
    FAutomationTestBase* Test;
    int32 Step = 0;
    FKey Held;
    double Next = 0.;
    bool bCapture = FParse::Param(FCommandLine::Get(),TEXT("CapturePlaces"));
    FVector Initial;
public:
    FLocationSteps(ARideController* PC,FAutomationTestBase* Owner) : Player(PC),Test(Owner) {}
    bool Update() override
    {
        auto* PC = Player.Get();
        if (!PC) return true;
        UWorld* World = PC->GetWorld();
        auto* Geo = ACesiumGeoreference::GetDefaultGeoreference(World);
        auto* Nav = PC->Navigator.Get();
        if (Held.IsValid())
        {
            PC->InputKey(FInputKeyParams(Held,IE_Released,0.,true));
            Held = FKey();
            return false;
        }
        if (Next > FPlatformTime::Seconds()) return false;
        auto Press = [&](FKey Key) {
            PC->InputKey(FInputKeyParams(Key,IE_Pressed,1.,true));
            Held = Key;
        };
        auto Check = [&](const TCHAR* Name) {
            const FVector LLH = Geo->GetOriginLongitudeLatitudeHeight();
            Test->TestTrue(TEXT("Applied lon lat"),FMath::IsNearlyEqual(LLH.X,Nav->Current.Longitude,1.e-6)
                && FMath::IsNearlyEqual(LLH.Y,Nav->Current.Latitude,1.e-6));
            int32 Active = 0, IonLayers = 0;
            for (TActorIterator<ACesium3DTileset> It(World); It; ++It)
            {
                if (It->IsHidden()) continue;
                ++Active;
                if (It->GetTilesetSource()==ETilesetSource::FromCesiumIon)
                {
                    ++IonLayers;
                    const auto* Server = It->GetCesiumIonServer();
                    Test->TestTrue(TEXT("ion uses the transient session token"),
                        It->GetIonAssetID()>0 && It->GetIonAccessToken().IsEmpty() &&
                        Server && Server->HasAnyFlags(RF_Transient) && !Server->DefaultIonAccessToken.IsEmpty());
                    continue;
                }
                Test->AddInfo(FString::Printf(TEXT("%s %.2f%% %s"),Name,It->GetLoadProgress(),*It->GetUrl()));
                Test->TestTrue(TEXT("Correct building layer or terrain"),
                    It->GetUrl().Contains(Nav->Current.LayerCode+TEXT("-bldg-")) || It->GetUrl().EndsWith(TEXT("terrain/layer.json")));
            }
            if (Nav->UsesIonBuildings()) Test->TestTrue(TEXT("ion buildings active"),IonLayers>0);
            Test->TestEqual(TEXT("Layer count"),Active,(Nav->UsesIonBuildings() || Nav->Current.LOD) ? 2 : 1);
        };
        auto Shot = [&](const TCHAR* Name) {
            if (bCapture) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(Name)+TEXT(".png")),false,false);
        };
        auto Wait = [&] { if (bCapture) Next=FPlatformTime::Seconds()+12.; };
        switch (Step++)
        {
        case 0:
            Initial=Geo->GetOriginLongitudeLatitudeHeight();
            Press(EKeys::Gamepad_Special_Left);
            break;
        case 1:
            Test->TestTrue(TEXT("View opens locations"),Nav->bOpen);
            Press(EKeys::Gamepad_DPad_Right);
            break;
        case 2:
            Press(EKeys::Gamepad_DPad_Down);
            break;
        case 3:
            Test->TestTrue(TEXT("Select Chuo ward"),Nav->Highlighted() && Nav->Highlighted()->Code==TEXT("13102"));
            Shot(TEXT("PlaceMenu"));
            break;
        case 4: Press(EKeys::Gamepad_FaceButton_Bottom); break;
        case 5:
            Test->TestTrue(TEXT("Gamepad applies municipality"),Nav->bExploring && Nav->Current.Code==TEXT("13102"));
            Test->TestFalse(TEXT("No invalid change"),Nav->GoToMunicipality(TEXT("東京都"),TEXT("大阪市")));
            Test->TestTrue(TEXT("Osaka"),Nav->GoToMunicipality(TEXT("大阪府"),TEXT("大阪市北区")));
            Wait();
            break;
        case 6:
            Check(TEXT("Osaka"));
            Shot(TEXT("PlaceOsaka"));
            break;
        case 7:
            Test->TestTrue(TEXT("Mountain town"),Nav->GoToMunicipality(TEXT("長野県"),TEXT("軽井沢町")));
            Wait();
            break;
        case 8:
            Check(TEXT("Karuizawa"));
            Shot(TEXT("PlaceKaruizawa"));
            break;
        case 9: Press(EKeys::M); break;
        case 10: Press(EKeys::Home); break;
        default:
            Test->TestFalse(TEXT("Returned home"),Nav->bExploring);
            Test->TestTrue(TEXT("Original georeference"),Initial.Equals(Geo->GetOriginLongitudeLatitudeHeight(),1.e-5));
            for (TActorIterator<ACesium3DTileset> It(World); It; ++It)
                Test->TestTrue(TEXT("Home building source"),!It->IsHidden() && (Nav->UsesIonBuildings()
                    ? It->GetTilesetSource()==ETilesetSource::FromCesiumIon
                    : It->GetTilesetSource()==ETilesetSource::FromUrl && It->GetUrl().Contains(TEXT("13101_chiyoda-ku"))));
            return true;
        }
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJapanMoveTest,"SimRealJapan.Locations.Travel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FJapanMoveTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld())
            if (auto* PC = Cast<ARideController>(Context.World()->GetFirstPlayerController()))
            {
                FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FLocationSteps>(PC,this));
                return true;
            }
    return false;
}
#endif
