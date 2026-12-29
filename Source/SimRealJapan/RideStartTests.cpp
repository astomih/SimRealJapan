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
        switch (Step++)
        {
        case 0:
            Nav->ReturnToTokyo();
            if (Ocean) WaterHome=Ocean->GetActorLocation();
            PC->Select(ERide::Kei);
            Press(EKeys::Gamepad_FaceButton_Top);
            break;
        case 1: Press(EKeys::Gamepad_FaceButton_Left); break;
        case 2:
            Test->TestTrue(TEXT("Tokyo map"),PC->IsPlacing());
            Wait(.4); break;
        case 3:
            CheckPin(); Press(EKeys::Gamepad_FaceButton_Bottom); break;
        case 4:
            Driving(ERide::Kei);
            Press(EKeys::Gamepad_FaceButton_Top); break;
        case 5: Press(EKeys::Gamepad_FaceButton_Left); break;
        case 6: Press(EKeys::Gamepad_FaceButton_Right); break;
        case 7:
            Test->TestTrue(TEXT("Return to selection"),!PC->IsPlacing() && PC->IsDriving() && PC->IsSelecting());
            Test->TestTrue(TEXT("Cancel preserves start"),PC->State().Position.Equals(Mark.Point,.01));
            Test->TestTrue(TEXT("Local map"),Nav->GoToMunicipality(TEXT("長野県"),TEXT("軽井沢町")));
            Wait(bCapture ? 4. : 2.);
            break;
        case 8: Press(EKeys::Tab); break;
        case 9: Shot(TEXT("StartMenu")); break;
        case 10: Press(EKeys::Enter); break;
        case 11: Mark=PC->Marker(); Press(EKeys::D); break;
        case 12: Press(EKeys::E); break;
        case 13:
            Test->TestTrue(TEXT("Move and turn"),PC->Marker().Point.X>Mark.Point.X && PC->Marker().Yaw>Mark.Yaw);
            Wait(bCapture ? 3. : .5);
            break;
        case 14: CheckPin(); Shot(TEXT("StartKei")); break;
        case 15: Press(EKeys::Enter); break;
        case 16:
            Driving(ERide::Kei);
            Test->TestTrue(TEXT("Stay local"),Nav->bExploring && PC->State().Position.Equals(Mark.Point,.5));
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Pressed,1.,false));
            Wait(.6);
            break;
        case 17:
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
            Test->TestTrue(TEXT("Drove off the pin"),FVector::Dist2D(Mark.Point,PC->State().Position)>.05);
            Press(EKeys::R);
            break;
        case 18:
            Test->TestTrue(TEXT("Reset to pin"),PC->State().Position.Equals(Mark.Point,.5));
            PC->Select(ERide::Train);
            Press(EKeys::Gamepad_DPad_Up);
            break;
        case 19: Wait(bCapture ? 3. : .3); break;
        case 20:
            CheckPin();
            Test->TestEqual(TEXT("Rail elevation"),Mark.Clearance,10.);
            Shot(TEXT("StartRail")); break;
        case 21: Press(EKeys::Enter); break;
        case 22: Wait(bCapture ? 3. : .3); break;
        case 23:
            Driving(ERide::Train);
            Test->TestTrue(TEXT("Bogies on translated track"),PC->State().Position.Equals(Mark.Point,.01));
            Shot(TEXT("StartTrain"));
            break;
        case 24: PC->Select(ERide::Jet); Press(EKeys::PageDown); break;
        case 25: CheckPin(); Press(EKeys::Enter); break;
        case 26:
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
        case 27: PC->Select(ERide::Ferry); Wait(1.); break;
        case 28: CheckPin(); Shot(TEXT("StartBay")); break;
        case 29: Press(EKeys::Enter); break;
        case 30: Wait(bCapture ? 5. : .4); break;
        case 31:
            Driving(ERide::Ferry);
            Test->TestTrue(TEXT("Local wave surface"),Ocean && !Ocean->IsHidden() && Ocean->GetActorLocation().Equals(Mark.Point*100.,.1));
            Shot(TEXT("StartFerry"));
            break;
        default:
            Nav->ReturnToTokyo();
            Test->TestTrue(TEXT("Restore ocean"),Ocean && !Ocean->IsHidden() && Ocean->GetActorLocation().Equals(WaterHome,.1));
            PC->Select(ERide::Kei);
            PC->Leave();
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
