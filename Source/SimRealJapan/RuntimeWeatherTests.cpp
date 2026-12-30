#include "LiveWeatherSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "DynamicWeatherSubsystem.h"
#include "RideGameMode.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "GameFramework/PlayerInput.h"
#include "UnrealClient.h"
#include "WaterActor.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherStorageTest,"SimRealJapan.Weather.Storage",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeatherStorageTest::RunTest(const FString&)
{
    const FString Path=FPaths::CreateTempFilename(*FPaths::ProjectSavedDir(),TEXT("Weather"),TEXT(".json"));
    FRuntimeWeatherSettings In,Out;
    In.Manual.WindVelocityMPS=FVector(-6,3.25,1);
    In.Manual.CloudType=EWeatherCloudType::Cirrus;
    In.Quality=EWeatherQuality::Epic;
    In.bLiveWeather=false;
    TestTrue(TEXT("Write JSON"),In.Save(Path));
    TestTrue(TEXT("Read JSON"),Out.Load(Path));
    TestTrue(TEXT("Exact round trip"),FRuntimeWeatherSettings::StaticStruct()->CompareScriptStruct(&In,&Out,0));
    FFileHelper::SaveStringToFile(TEXT("{broken"),*Path);
    TestFalse(TEXT("Malformed"),Out.Load(Path));
    TestTrue(TEXT("Unchanged after failure"),!Out.bLiveWeather && Out.Quality==EWeatherQuality::Epic);
    In.LocalDate=20260229;
    TestFalse(TEXT("Reject invalid date"),In.IsValid());
    In.LocalDate=20240229;
    TestTrue(TEXT("Leap year"),In.IsValid());
    In.LocalHour=24;
    TestFalse(TEXT("Reject invalid time"),In.Save(Path));
    IFileManager::Get().Delete(*Path);
    FLocalWeather Report;
    Report.TemperatureC=-3;
    Report.PrecipitationMmPerHour=12;
    Report.WindFromDegrees=90;
    Report.WindSpeedMS=8;
    const FWeatherState State=ULiveWeatherSubsystem::FromReport(Report);
    TestEqual(TEXT("Snow rate"),State.SnowRateMMPerHour,12.f);
    TestTrue(TEXT("East wind"),State.WindVelocityMPS.Equals(FVector(-8,0,0),.001));
    return true;
}

class FWeatherMenuSteps : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Player;
    FAutomationTestBase* Test;
    int Step=0;
    FKey Held;
    double Next=0;
public:
    FWeatherMenuSteps(ARideController* PC,FAutomationTestBase* T):Player(PC),Test(T) {}
    virtual bool Update() override
    {
        auto* PC=Player.Get();
        if (!PC) { Test->AddError(TEXT("Missing controller")); return true; }
        UWorld* W=PC->GetWorld();
        auto* Live=W->GetSubsystem<ULiveWeatherSubsystem>();
        auto* Sky=W->GetSubsystem<UDynamicWeatherSubsystem>()->GetWeatherActor();
        if (!Sky) { Test->AddError(TEXT("No DynamicWeather actor on TokyoStation")); return true; }
        if (Held.IsValid())
        {
            PC->InputKey(FInputKeyParams(Held,IE_Released,0.,Held.IsGamepadKey()));
            Held=FKey();
            return false;
        }
        if (FPlatformTime::Seconds()<Next) return false;
        auto Press=[&](FKey K)
        {
            PC->InputKey(FInputKeyParams(K,IE_Pressed,1.,K.IsGamepadKey()));
            Held=K;
        };
        auto Capture=[&](const TCHAR* Name)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(Name)+TEXT(".png")),false,false);
            Next=FPlatformTime::Seconds()+.5;
        };
        auto Check=[&]()
        {
            Test->TestFalse(TEXT("Manual weather"),Live->Settings.bLiveWeather);
            Test->TestFalse(TEXT("Manual sea"),Live->Settings.bLiveWaves);
            Test->TestEqual(TEXT("Saved rain"),Sky->GetWeatherState().RainRateMMPerHour,7.f);
            Test->TestEqual(TEXT("Preset label"),Live->PresetIndex,6);
            Test->TestEqual(TEXT("Restored UTC"),Sky->Time->Clock.DateTimeUTC,FDateTime(2027,2,12,5,0));
            Test->TestEqual(TEXT("Fixed time"),Sky->Time->Clock.TimeScale,0.f);
            Test->TestEqual(TEXT("Restored quality"),int(Sky->Quality),int(EWeatherQuality::Epic));
            TActorIterator<AWaterActor> Water(W);
            Test->TestTrue(TEXT("Manual waves applied"),Water && Water->SeaState.Hs==2.5f && Water->SeaState.Tp==9.f);
        };
        switch (Step++)
        {
        case 0:
            if (FParse::Param(FCommandLine::Get(),TEXT("CheckWeatherRestart"))) { Check(); return true; }
            if (Live->Weather.bValid)
            {
                Test->TestTrue(TEXT("Live weather received"),Sky->Source==EWeatherSource::Observation || Sky->Source==EWeatherSource::Forecast);
                Test->TestEqual(TEXT("Live temperature"),Sky->GetWeatherState().TemperatureC,Live->Weather.TemperatureC,.02f);
            }
            Press(EKeys::F6); break;
        case 1:
            Test->TestTrue(TEXT("Keyboard opened"),PC->WeatherOpen());
            Capture(TEXT("WeatherLive")); break;
        case 2:
        {
            auto S=Live->Settings;
            S.bLiveWaves=false;
            S.bRealClock=false;
            S.WaveHeightM=2.5f;
            S.PeakPeriodS=9;
            S.Quality=EWeatherQuality::Epic;
            S.TimeScale=0;
            S.BlendSeconds=0;
            S.LocalDate=20270212;
            S.LocalHour=14;
            Test->TestTrue(TEXT("Manual sea and clock"),Live->ApplySettings(S));
            Test->TestTrue(TEXT("Rain preset"),Live->ChoosePreset(6));
            Press(EKeys::Gamepad_RightShoulder); break;
        }
        case 3:
            Test->TestEqual(TEXT("Manual tab"),PC->WeatherPage,1);
            Press(EKeys::Gamepad_FaceButton_Left); break;
        case 4:
            Test->TestFalse(TEXT("Saved"),Live->bDirty);
            Check();
            Capture(TEXT("WeatherManual")); break;
        case 5: Press(EKeys::Gamepad_DPad_Right); break;
        case 6:
            Test->TestEqual(TEXT("Preset change"),Sky->GetWeatherState().RainRateMMPerHour,42.f);
            Press(EKeys::F9); break;
        case 7:
            Check();
            Press(EKeys::Gamepad_FaceButton_Right); break;
        case 8:
            Test->TestFalse(TEXT("Closed"),PC->WeatherOpen());
            Press(EKeys::Gamepad_LeftThumbstick); break;
        case 9:
            Test->TestTrue(TEXT("Controller opened"),PC->WeatherOpen());
            Press(EKeys::PageDown); break;
        case 10: Capture(TEXT("WeatherTime")); break;
        case 11: Press(EKeys::PageDown); break;
        case 12: Capture(TEXT("WeatherQuality")); break;
        default: return true;
        }
        return false;
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherMenuTest,"SimRealJapan.Weather.Menu",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeatherMenuTest::RunTest(const FString&)
{
    // ユーザーの保存先とは分離した専用起動時だけ書き込む。
    if (!FParse::Param(FCommandLine::Get(),TEXT("TestWeatherMenu")))
    {
        AddInfo(TEXT("Menu requires -TestWeatherMenu on TokyoStation"));
        return true;
    }
    for (const auto& C:GEngine->GetWorldContexts())
        if (C.World() && C.World()->IsGameWorld())
            if (auto* PC=Cast<ARideController>(C.World()->GetFirstPlayerController()))
            {
                FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FWeatherMenuSteps>(PC,this));
                return true;
            }
    return false;
}
#endif
