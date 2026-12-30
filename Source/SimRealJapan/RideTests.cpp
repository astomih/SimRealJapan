#include "RideGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FerryBuoyancy.h"
#include "VehicleTrails.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"
#include "WaterActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRideDynamicsTest,"SimRealJapan.Vehicles.Dynamics",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRideDynamicsTest::RunTest(const FString& Parameters)
{
    const auto& Hull = FFerryBuoyancy::Get();
    auto Sea = [](FVector) { return -3.2; };
    auto At = [&](double Z) { return Hull.Submerged(FVector(0,0,Z),FQuat::Identity,Sea); };
    const auto Design = At(-3.2);
    AddInfo(FString::Printf(TEXT("Design displacement %.2f m3, mass %.2f t, CB %s"),Design.Volume,
        Hull.MassKg / 1000.,*Design.Center().ToString()));
    TestTrue(TEXT("Full volume agrees with Blender"),FMath::Abs(At(-10.).Volume - 3186.56936) < .05);
    TestTrue(TEXT("No displacement above water"),At(1.).Volume == 0.);
    TestTrue(TEXT("Archimedes equilibrium"),FMath::Abs(Design.Volume * 1025. - Hull.MassKg) < .01);
    TestTrue(TEXT("Immersion increases displaced volume"),At(-3.6).Volume > Design.Volume && Design.Volume > At(-2.9).Volume);
    TestTrue(TEXT("Hull symmetry"),FMath::Abs(Design.Center().Y)<.002);
    TArray<FVector> Contact;
    const FVector AtSea(500.,7500.,-3.2);
    Hull.Waterline(AtSea,FQuat::Identity,Sea,Contact);
    FBox Bounds(ForceInit);
    for (const FVector& P : Contact) Bounds += P;
    TestTrue(TEXT("Design waterline follows full length and beam"),Contact.Num()>200
        && Bounds.GetSize().X > 48. && Bounds.GetSize().Y > 10. && Bounds.GetSize().Z < .001);
    Hull.Waterline(FVector(0,0,5.),FQuat::Identity,Sea,Contact);
    TestTrue(TEXT("No foam on dry hull"),Contact.IsEmpty());
    FRideDynamics Body;
    Body.Reset(ERide::Ferry);
    Body.Position.Z += .65;
    Body.Attitude.Roll = 7.;
    Body.Attitude.Pitch = -3.;
    Body.Step(.05,{},Sea,-1.);
    TestTrue(TEXT("Righting torque"),Body.RollRate < 0. && Body.PitchRate > 0. && Body.VerticalSpeed < 0.);
    for (int32 I=0; I<70; ++I) Body.Step(.2,{},Sea,-1.);
    TestTrue(TEXT("Settles at design draft"),FMath::Abs(Body.Position.Z+3.2)<.01
        && FMath::Abs(Body.Attitude.Pitch)<.1 && FMath::Abs(Body.Attitude.Roll)<.2);
    Body.Step(.2,{},[](FVector P){ return -3.2 + .04 * (P.X - 500.); },-1.);
    TestTrue(TEXT("Beam sea changes heel"),FMath::Abs(Body.Attitude.Roll)>.02);
    // 軽ワゴンの加速・惰行・制動は実際の物理シーンで CarRoad が検証する。
    for (ERide Kind : {ERide::Train, ERide::Ferry, ERide::Jet})
    {
        Body.Reset(Kind);
        FRideInput Input;
        Input.Thrust = 1.;
        Input.Steer = .5;
        Input.Pitch = .6;
        const double Initial = Body.Speed;
        for (int32 I=0; I<12; ++I) Body.Step(.2,Input,Sea,-1.);
        TestTrue(TEXT("Positive thrust"),Body.Speed > Initial);
        const double Powered = Body.Speed;
        Body.Step(.1,{},Sea,-1.);
        TestTrue(TEXT("Retains momentum"),Body.Speed > .85 * Powered);
        Input = {};
        Input.Brake = 1.;
        Body.Step(.2,Input,Sea,-1.);
        TestTrue(TEXT("Brake"),Body.Speed < Powered);
        if (Kind == ERide::Jet)
            TestTrue(TEXT("Climbs and banks"),Body.Position.Z > 520. && Body.Attitude.Roll > 0. && Body.YawRate > 0.);
        if (Kind == ERide::Train)
        {
            Body.TrackDistance = 400.;
            Body.Step(.2,{},Sea,-1.);
            TestTrue(TEXT("Curved track"),Body.Attitude.Yaw > -90.);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRideSelectionTest,"SimRealJapan.Vehicles.Selector",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

class FRideSequence final : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Controller;
    FAutomationTestBase* Test;
    int32 Frame = 0;
    double StartRideTime = 0.;
    FKey LastKey;
    bool bEffects = FParse::Param(FCommandLine::Get(),TEXT("CaptureTrails"));
    bool bRecord = bEffects && FParse::Param(FCommandLine::Get(),TEXT("CaptureTrailFrames"));
    int32 ShotFrame = 0;
    bool bCapture = bEffects || FParse::Param(FCommandLine::Get(),TEXT("CaptureRides"));
public:
    FRideSequence(ARideController* InController, FAutomationTestBase* InTest)
        : Controller(InController), Test(InTest) {}

    virtual bool Update() override
    {
        ARideController* PC = Controller.Get();
        if (!PC) { Test->AddError(TEXT("No player controller")); return true; }
        if (LastKey.IsValid())
        {
            PC->InputKey(FInputKeyParams(LastKey,IE_Released,0.,true));
            LastKey = FKey();
        }
        auto Tap = [&](FKey K) {
            PC->InputKey(FInputKeyParams(K,IE_Pressed,1.,true));
            LastKey = K;
        };
        auto Capture = [&](const FString& Name) {
            if (bCapture) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / (Name+TEXT(".png")),false,false);
        };
        const int32 I = Frame / 32, Phase = Frame++ % 32;
        if (I == 4)
        {
            if (Phase == 0) Tap(EKeys::Gamepad_FaceButton_Right);
            if (Phase < 3) return false;
            Test->TestTrue(TEXT("Back to free camera"),!PC->IsDriving() && PC->GetViewTarget() == PC->GetPawn());
            return true;
        }
        if (Phase == 0) Tap(EKeys::Gamepad_FaceButton_Top);
        if (Phase == 3)
        {
            Test->TestTrue(TEXT("Y opens selector"),PC->IsSelecting());
            if (I > 0) Tap(EKeys::Gamepad_DPad_Right);
        }
        if (Phase == 6)
        {
            Test->TestEqual(TEXT("D-pad selection"),PC->Highlight(),I);
            if (!I) Capture(TEXT("RideMenu"));
        }
        if (Phase == 8) Tap(EKeys::Gamepad_FaceButton_Bottom);
        if (Phase == 12)
        {
            StartRideTime = FPlatformTime::Seconds();
            ShotFrame = 0;
            Test->TestTrue(TEXT("A selects and attaches chase camera"),PC->IsDriving() && !PC->IsSelecting()
                && PC->GetViewTarget()!=PC->GetPawn() && static_cast<int32>(PC->State().Kind)==I);
        }
        if (Phase >= 13 && Phase < 27)
        {
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis,1.,.016f,1,true));
            const double Elapsed = bRecord ? ShotFrame / 30. : FPlatformTime::Seconds() - StartRideTime;
            const double Duration = bEffects && I == 2 ? 17. : (bEffects && I == 1 ? 6. : 2.8);
            if (bCapture && Phase == 14 && Elapsed < Duration) --Frame;
            if (bRecord)
            {
                // Use -UseFixedTimeStep -FPS=30 to capture the last seconds of each test drive.
                const int32 Frames[] = {75,90,150,75};
                const int32 Index = ShotFrame++ - FMath::RoundToInt(Duration*30.) + Frames[I];
                if (Index >= 0 && Index < Frames[I])
                    Capture(FString::Printf(TEXT("TrailFrames/%d_%04d"),I,Index));
            }
            if (I == 0 && Phase > 15) PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX,.6,.016f,1,true));
            if (bCapture && (I > 0 || bEffects))
                PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightX,Elapsed < (bEffects && I==2 ? .95 : .54) ? .65 : 0.,.016f,1,true));
            if (bEffects && I == 2)
            {
                PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightY,Elapsed < .30 ? .61 : 0.,.016f,1,true));
                PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX,Elapsed > 13. ? .68 : 0.,.016f,1,true));
            }
            if (bEffects && I < 2 && Elapsed > Duration-.47)
                PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftTriggerAxis,.92,.016f,1,true));
        }
        if (Phase == 27)
        {
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftTriggerAxis,0.,.016f,1,true));
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_RightTriggerAxis,0.,.016f,1,true));
            PC->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX,0.,.016f,1,true));
            Test->TestTrue(FString::Printf(TEXT("RT accelerates ride %d"),I),PC->State().Speed > (I == 3 ? 108. : 0.));
            if (I == 0) Test->TestTrue(TEXT("Analog steering"),PC->State().Steering > 0.);
            if (bCapture)
            {
                bool bDrawn = false;
                for (TActorIterator<AMovingVehicle> It(PC->GetWorld()); It; ++It)
                    if (It->Trails && It->Trails->GetNumSections() && It->Trails->GetMaterial(0)
                        && (I!=2 || It->Trails->HasWake())) bDrawn = true;
                Test->TestTrue(FString::Printf(TEXT("Travel FX generated for ride %d"),I),bDrawn);
            }
            Capture(FString::Printf(TEXT("%s%d"),bEffects ? TEXT("Travel") : TEXT("Ride"),I));
        }
        if (Phase == 29) Tap(EKeys::Gamepad_FaceButton_Left);
        if (Phase == 31)
            Test->TestTrue(TEXT("X resets position and speed"),FMath::Abs(PC->State().Speed - (I == 3 ? 108. : 0.)) < .01);
        return false;
    }
};

bool FRideSelectionTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld()) World = Context.World();
    if (!TestNotNull(TEXT("Game world"),World)) return false;
    auto* PC = Cast<ARideController>(World->GetFirstPlayerController());
    if (!TestNotNull(TEXT("Ride controller"),PC)) return false;
    PC->TokyoTestCourse();
    TActorIterator<AWaterActor> Waters(World);
    if (Waters)
    {
        AWaterActor* Water = *Waters;
        const auto Surface = [Water](FVector P) { return Water->SurfaceZAt(P * 100.) / 100.; };
        const double Start = FPlatformTime::Seconds();
        FRideDynamics Ferry;
        Ferry.Reset(ERide::Ferry);
        for (int32 I=0; I<30; ++I) Ferry.Step(1./60.,{},Surface,-1.);
        AddInfo(FString::Printf(TEXT("FFT buoyancy %.3f ms/frame, Z=%.3f"),(FPlatformTime::Seconds()-Start)*1000./30.,Ferry.Position.Z));
        TestTrue(TEXT("FFT hull stable"),FMath::IsFinite(Ferry.Position.Z) && FMath::Abs(Ferry.Position.Z+3.2) < 5.);
    }
    else AddError(TEXT("CustomWater missing in test level"));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FRideSequence>(PC,this));
    return true;
}
#endif
