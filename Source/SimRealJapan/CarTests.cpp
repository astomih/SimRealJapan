#include "RideGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCarRoadTest,"SimRealJapan.Vehicles.CarRoad",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

class FCarRoadSequence final : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Controller;
    TWeakObjectPtr<AActor> Ramp;
    FAutomationTestBase* Test;
    FKey LastKey;
    int32 Frame = 0;
    int32 Grade = 0;
    double Elapsed = 0.;
    double Speed[3] = {};
    FVector Start, Paused;
    double PausedSpeed = 0.;
    const bool bCapture = FParse::Param(FCommandLine::Get(),TEXT("CaptureCarViews"));

public:
    FCarRoadSequence(ARideController* PC, FAutomationTestBase* InTest)
        : Controller(PC), Test(InTest) {}

    virtual bool Update() override
    {
        ARideController* PC = Controller.Get();
        if (!PC)
        {
            if (Ramp.IsValid()) Ramp->Destroy();
            Test->AddError(TEXT("Controller lost"));
            return true;
        }
        auto Tap = [&](FKey Key) {
            PC->InputKey(FInputKeyParams(Key,IE_Pressed,1.,Key.IsGamepadKey()));
            LastKey = Key;
        };
        if (LastKey.IsValid())
        {
            PC->InputKey(FInputKeyParams(LastKey,IE_Released,0.,LastKey.IsGamepadKey()));
            LastKey = FKey();
        }
        const FRideDynamics& Ride = PC->State();
        if (Frame == 0)
        {
            PC->TokyoTestCourse();
            if (!Test->TestTrue(TEXT("Select car"),PC->Select(ERide::Kei))) return true;
            Start = Ride.Position;
        }
        if (Frame < 60)
        {
            const int32 Index = Frame/12;
            if (Frame%12 == 0 && Index != 0) Tap(Index==4 ? EKeys::C : EKeys::Gamepad_RightShoulder);
            if (Frame%12 == 10)
            {
                Test->TestEqual(TEXT("Camera cycle"),int32(PC->CameraView()),Index%4);
                const FVector Mount = Ride.Attitude.UnrotateVector(PC->GetViewTarget()->GetActorLocation()*.01-Ride.Position);
                Test->TestTrue(TEXT("Camera mount"),Index==1 ? Mount.Y>.2 && Mount.Z>1.3 :
                    Index==2 ? Mount.X>1. && Mount.Z>1. : Index==3 ? Mount.X>1.75 && Mount.Z<.6 : Mount.X<0.);
                if (bCapture && Index<4)
                    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() /
                        FString::Printf(TEXT("CarView%d.png"),Index),false,false);
            }
            ++Frame;
            return false;
        }
        auto SetRamp = [&](const FRotator& Rotation) {
            Ramp->SetActorLocationAndRotation(Start*100. + FVector(0,0,80.)
                - Rotation.RotateVector(FVector(0,0,20.)),Rotation);
        };
        if (Frame == 70)
        {
            // 平面から発進し、リセットなしで走行中に路面の前後・左右の勾配を変える。
            if (Elapsed == 0.)
            {
                Test->TestTrue(TEXT("Start level"),FMath::Abs(Ride.Attitude.Pitch)<.1 && FMath::Abs(Ride.Attitude.Roll)<.1);
                PC->InputKey(FInputKeyParams(EKeys::W,IE_Pressed,1.,false));
            }
            Elapsed += FMath::Min(PC->GetWorld()->GetDeltaSeconds(),1.f/30.f);
            const double Alpha = FMath::Clamp((Elapsed-.1)/.55,0.,1.);
            SetRamp(FRotator(5.*Alpha,-90.,-3.*Alpha));
            if (Elapsed < 1.2) return false;
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
            Test->AddInfo(FString::Printf(TEXT("CarRoad moving slope pitch %.2f roll %.2f speed %.3f"),
                Ride.Attitude.Pitch,Ride.Attitude.Roll,Ride.Speed));
            Test->TestTrue(TEXT("Follows change of slope in motion"),Ride.bGrounded && Ride.Speed>1.
                && FMath::Abs(Ride.Attitude.Pitch-5.)<2. && FMath::Abs(Ride.Attitude.Roll+3.)<1.);
            Ramp->Destroy();
            Elapsed = 0.;
            Frame = 100;
            return false;
        }
        if (Frame >= 100)
        {
            // 走行中に操舵・視点切替・メニュー停止・再開を行う。
            switch (Frame++)
            {
                case 100: Tap(EKeys::R); break;
                case 101:
                    PC->InputKey(FInputKeyParams(EKeys::W,IE_Pressed,1.,false));
                    PC->InputKey(FInputKeyParams(EKeys::D,IE_Pressed,1.,false));
                    break;
                case 102: Tap(EKeys::Gamepad_RightShoulder); break;
                case 103:
                    Elapsed += PC->GetWorld()->GetDeltaSeconds();
                    if (Elapsed < 1.25) --Frame;
                    break;
                case 104:
                    PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
                    PC->InputKey(FInputKeyParams(EKeys::D,IE_Released,0.,false));
                    Test->TestTrue(TEXT("Steering turns moving car"),Ride.Attitude.Yaw>-87. && Ride.Speed>1.);
                    Test->TestTrue(TEXT("Switch while accelerating"),PC->CameraView()==ECarView::Driver);
                    Paused = Ride.Position;
                    PausedSpeed = Ride.Speed;
                    Tap(EKeys::Tab);
                    break;
                case 119:
                    Test->TestTrue(TEXT("Menu suspends car"),PC->IsSelecting() && Ride.Position.Equals(Paused,.001));
                    Tap(EKeys::Tab);
                    break;
                case 122:
                    Test->TestTrue(TEXT("Resume without falling"),FMath::Abs(Ride.Position.Z-Paused.Z)<.1
                        && Ride.Speed>.7*PausedSpeed && FVector::Dist(Ride.Position,Paused)>.001);
                    Tap(EKeys::R);
                    break;
                case 123:
                    Test->TestTrue(TEXT("Reset keeps driver view"),PC->CameraView()==ECarView::Driver && Ride.Position.Equals(Start,.01));
                    Tap(EKeys::Enter);
                    break;
                case 124: Tap(EKeys::W); LastKey = FKey(); break;
                case 133:
                    PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
                    Test->TestTrue(TEXT("Reverse under power"),Ride.bReverse && Ride.Speed<0.);
                    PC->Leave();
                    return true;
            }
            return false;
        }
        if (!Ramp.IsValid())
        {
            Ramp = PC->GetWorld()->SpawnActor<AActor>();
            auto* Box = NewObject<UBoxComponent>(Ramp.Get());
            Ramp->SetRootComponent(Box);
            Box->InitBoxExtent(FVector(1500.,350.,20.));
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCollisionResponseToAllChannels(ECR_Ignore);
            Box->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            Box->RegisterComponent();
        }
        const double Pitch[] = {6.,0.,-6.};
        const FRotator Rotation(Pitch[Grade],-90.,Grade==1 ? 0. : 4.);
        if (Frame == 60)
        {
            SetRamp(Rotation);
            Tap(EKeys::R);
            ++Frame;
            return false;
        }
        if (Frame == 61)
        {
            Test->TestTrue(TEXT("Initial pitch and camber"),Ride.Attitude.Equals(Rotation,.6));
            Tap(EKeys::W);
            LastKey = FKey();
            ++Frame;
            return false;
        }
        Elapsed += FMath::Min(PC->GetWorld()->GetDeltaSeconds(),1.f/30.f);
        if (Frame == 62 && Elapsed >= .9)
        {
            PC->InputKey(FInputKeyParams(EKeys::W,IE_Released,0.,false));
            Speed[Grade] = Ride.Speed;
            Test->AddInfo(FString::Printf(TEXT("CarRoad grade %+.0f speed %.3f m/s pitch %.2f roll %.2f z %.3f"),
                Pitch[Grade],Ride.Speed,Ride.Attitude.Pitch,Ride.Attitude.Roll,Ride.Position.Z));
            Test->TestTrue(TEXT("Suspension follows grade"),Ride.bGrounded && Ride.Speed>1.
                && FMath::Abs(Ride.Attitude.Pitch-Rotation.Pitch)<2.5 && FMath::Abs(Ride.Attitude.Roll-Rotation.Roll)<1.);
            ++Frame;
        }
        if (Frame == 63 && Elapsed >= 1.)
        {
            Test->TestTrue(TEXT("Car coasts"),Ride.Speed>.8*Speed[Grade]);
            Tap(EKeys::S);
            LastKey = FKey();
            ++Frame;
        }
        if (Frame < 64 || Elapsed < 1.3) return false;
        PC->InputKey(FInputKeyParams(EKeys::S,IE_Released,0.,false));
        Test->TestTrue(TEXT("Car brakes"),Ride.Speed<Speed[Grade]-.5);
        Frame = 60;
        Elapsed = 0.;
        if (++Grade < 3) return false;
        Test->TestTrue(TEXT("Gravity changes speed on slopes"),Speed[0]+.4<Speed[1] && Speed[1]+.4<Speed[2]);
        SetRamp(FRotator(0.,-90.,0.));
        Tap(EKeys::R);
        Frame = 70;
        return false;
    }
};

bool FCarRoadTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld()) World = Context.World();
    auto* PC = World ? Cast<ARideController>(World->GetFirstPlayerController()) : nullptr;
    if (!TestNotNull(TEXT("Ride controller"),PC)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCarRoadSequence>(PC,this));
    return true;
}
#endif
