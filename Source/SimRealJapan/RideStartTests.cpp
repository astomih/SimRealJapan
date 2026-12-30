#include "RideGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "JapanNavigator.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"
#include "WaterActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRideStartTest,"SimRealJapan.Vehicles.StartPoint",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

class FRideStartSteps : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Player;
    FAutomationTestBase* Test;
    int32 Step = 0;
    FKey Held;
    double Next = 0.;
    bool bCapture = FParse::Param(FCommandLine::Get(),TEXT("CaptureStarts"));
    const bool bCaptureTokyo = FParse::Param(FCommandLine::Get(),TEXT("CaptureTokyo"));
    FRideStart Mark;
    FVector WaterHome;
public:
    FRideStartSteps(ARideController* PC,FAutomationTestBase* Owner) : Player(PC),Test(Owner) {}
    bool Update() override
    {
        auto* PC = Player.Get();
        if (!PC) { Test->AddError(TEXT("No player")); return true; }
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
        auto Shot = [&](const TCHAR* Name) {
            if (bCapture) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(Name)+TEXT(".png")),false,false);
        };
        auto Wait = [&](double Seconds) { Next=FPlatformTime::Seconds()+Seconds; };
        auto CheckPin = [&] {
            Mark = PC->Marker();
            Test->TestTrue(FString::Printf(TEXT("Valid pin step %d: %s"),Step,*PC->PlacementError()),
                PC->IsPlacing() && PC->PlacementError().IsEmpty());
        };
        auto Driving = [&](ERide Kind) {
            return Test->TestTrue(FString::Printf(TEXT("Custom ride %d: %s"),int(Kind),*PC->PlacementError()),
                PC->IsDriving() && !PC->IsPlacing() && PC->CustomStart() && PC->State().Kind==Kind);
        };
        TActorIterator<AWaterActor> Ocean(PC->GetWorld());
        auto TokyoShot = [&](const TCHAR* Name) {
            if (bCaptureTokyo) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(Name)+TEXT(".png")),false,false);
        };
        switch (Step++)
        {
        case 0:
            Nav->ReturnToTokyo();
            if (Ocean) WaterHome=Ocean->GetActorLocation();
            Press(EKeys::Gamepad_FaceButton_Top);
            break;
        case 1:
            Test->TestTrue(TEXT("Chiyoda selector"),Nav->bExploring && Nav->Current.Code==TEXT("13101") && PC->IsSelecting());
            if (!PC->IsSelecting()) return true;
            if (PC->Highlight()!=int32(ERide::Kei))
            {
                Press(EKeys::Gamepad_DPad_Right);
                --Step;
                break;
            }
            Press(EKeys::Gamepad_FaceButton_Bottom);
            break;
        case 2:
            Test->TestTrue(TEXT("Chiyoda pin map before spawn"),PC->IsPlacing() && !PC->IsDriving());
            Wait(2.); break;
        case 3:
            TokyoShot(TEXT("StartTokyo"));
            break;
        case 4:
            CheckPin(); Press(EKeys::Gamepad_FaceButton_Bottom); break;
        case 5:
            Driving(ERide::Kei);
            Wait(.8);
            break;
        case 6:
            TokyoShot(TEXT("TokyoCar"));
            Test->TestTrue(TEXT("Car stays on Chiyoda road"),PC->State().bGrounded && FVector::Dist(PC->State().Position,Mark.Point)<.5);
            Mark.Point = PC->State().Position;
            break;
        case 7: Press(EKeys::Gamepad_FaceButton_Top); break;
        case 8: Press(EKeys::Gamepad_FaceButton_Left); break;
        case 9: Press(EKeys::Gamepad_FaceButton_Right); break;
        case 10:
            Test->TestTrue(TEXT("Return to selection"),!PC->IsPlacing() && PC->IsDriving() && PC->IsSelecting());
            Test->TestTrue(TEXT("Cancel preserves start"),PC->State().Position.Equals(Mark.Point,.01));
            Test->TestTrue(TEXT("Local map"),Nav->GoToMunicipality(TEXT("長野県"),TEXT("軽井沢町")));
            Wait(bCapture ? 4. : 2.);
            break;
        case 11: Press(EKeys::Tab); break;
        case 12: Shot(TEXT("StartMenu")); break;
        case 13: Press(EKeys::Enter); break;
        case 14: Mark=PC->Marker(); Press(EKeys::D); break;
        case 15: Press(EKeys::E); break;
        case 16:
            Test->TestTrue(TEXT("Move and turn"),PC->Marker().Point.X>Mark.Point.X && PC->Marker().Yaw>Mark.Yaw);
            Wait(bCapture ? 3. : .5);
            break;
        case 17: CheckPin(); Shot(TEXT("StartKei")); break;
        case 18: Press(EKeys::Enter); break;
        case 19:
            Driving(ERide::Kei);
            Test->TestTrue(TEXT("Stay local"),Nav->bExploring && PC->State().Position.Equals(Mark.Point,.5));
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Pressed,1.,false));
            Wait(.6);
            break;
        case 20:
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
            Test->TestTrue(TEXT("Drove off the pin"),FVector::Dist2D(Mark.Point,PC->State().Position)>.05);
            Press(EKeys::R);
            break;
        case 21:
            Test->TestTrue(TEXT("Reset to pin"),PC->State().Position.Equals(Mark.Point,.5));
            PC->Select(ERide::Train);
            Press(EKeys::Gamepad_DPad_Up);
            break;
        case 22: Wait(bCapture ? 3. : .3); break;
        case 23:
            CheckPin();
            Test->TestEqual(TEXT("Rail elevation"),Mark.Clearance,10.);
            Shot(TEXT("StartRail")); break;
        case 24: Press(EKeys::Enter); break;
        case 25: Wait(bCapture ? 3. : .3); break;
        case 26:
            Driving(ERide::Train);
            Test->TestTrue(TEXT("Bogies on translated track"),PC->State().Position.Equals(Mark.Point,.01));
            Shot(TEXT("StartTrain"));
            break;
        case 27: PC->Select(ERide::Jet); Press(EKeys::PageDown); break;
        case 28: CheckPin(); Press(EKeys::Enter); break;
        case 29:
            Driving(ERide::Jet);
            Test->TestTrue(TEXT("Jet height"),FMath::IsNearlyEqual(PC->State().Position.Z,Mark.Point.Z,.25) && Mark.Clearance==420.);
            {
                FJapanPlace Bay;
                Bay.Latitude=35.57; Bay.Longitude=139.85;
                Bay.Municipality=TEXT("東京湾");
                Nav->Navigate(Bay);
            }
            Wait(bCapture ? 4. : 2.);
            break;
        case 30: PC->Select(ERide::Ferry); Wait(1.); break;
        case 31: CheckPin(); Shot(TEXT("StartBay")); break;
        case 32: Press(EKeys::Enter); break;
        case 33: Wait(bCapture ? 5. : .4); break;
        case 34:
            Driving(ERide::Ferry);
            Test->TestTrue(TEXT("Local wave surface"),Ocean && !Ocean->IsHidden() && Ocean->GetActorLocation().Equals(Mark.Point*100.,.1));
            Shot(TEXT("StartFerry"));
            break;
        case 35:
            Nav->ReturnToTokyo();
            Test->TestTrue(TEXT("Hide local waves on return"),Ocean && Ocean->IsHidden() && Ocean->GetActorLocation().Equals(WaterHome,.1));
            PC->Select(ERide::Ferry);
            Wait(2.);
            break;
        case 36:
            TokyoShot(TEXT("TokyoBayPin"));
            CheckPin();
            break;
        case 37: Press(EKeys::Enter); break;
        case 38:
            Driving(ERide::Ferry);
            break;
        default:
            Nav->ReturnToTokyo();
            Test->TestTrue(TEXT("Hide local waves on return"),Ocean && Ocean->IsHidden() && Ocean->GetActorLocation().Equals(WaterHome,.1));
            Test->TestTrue(TEXT("Home returns to Chiyoda"),Nav->bExploring && Nav->Current.Code==TEXT("13101"));
            return true;
        }
        return false;
    }
};

bool FRideStartTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld())
            if (auto* PC = Cast<ARideController>(Context.World()->GetFirstPlayerController()))
            {
                FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FRideStartSteps>(PC,this));
                return true;
            }
    return false;
}
#endif
