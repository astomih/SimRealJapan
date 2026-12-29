#include "DynamicWeatherSubsystem.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "WeatherFeed.h"
#include "WeatherZone.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Camera/CameraActor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RHIStats.h"

namespace DWTest
{
constexpr EAutomationTestFlags Flags = EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter;
UWorld* GameWorld()
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld()) return Context.World();
    return nullptr;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDWModel,"DynamicWeather.Model",DWTest::Flags)
bool FDWModel::RunTest(const FString&)
{
    FWeatherState Dry,Storm;
    Storm.RainRateMMPerHour = 28.f;
    Storm.CloudCoverage = 1.f;
    FWeatherTransition Curve;
    TestEqual(TEXT("Linear"),FWeatherState::Blend(Dry,Storm,.5).RainRateMMPerHour,14.f);
    auto Mid = FWeatherState::Blend(Dry,Storm,.4,&Curve);
    TestTrue(TEXT("Clouds first"),Mid.CloudCoverage>.8 && Mid.RainRateMMPerHour==0);
    FWeatherAccumulation Film;
    Film.Integrate(Storm,120.);
    TestTrue(TEXT("Wet and puddles"),Film.Wetness>.9 && Film.PuddleAmount>0);
    Film.Integrate(Dry,600.);
    TestTrue(TEXT("Evaporation"),Film.Wetness<1 && Film.Wetness>0);
    Storm.TemperatureC=-4;
    Storm.SnowRateMMPerHour=4;
    Film.Integrate(Storm,3600.);
    TestTrue(TEXT("Snow and ice"),FMath::IsNearlyEqual(Film.SnowDepthM,.04f) && Film.IceAmount>0);
    Film.Integrate(Dry,3600.);
    TestTrue(TEXT("Melt"),Film.SnowDepthM<.04);
    auto* T=NewObject<UWeatherTimeComponent>();
    T->Location.Latitude=0;
    T->Location.Longitude=0;
    T->Location.TimeZoneOffsetHours=0;
    const FDateTime Noon(2026,3,20,12,0);
    T->Clock.DateTimeUTC=Noon;
    T->Calculate();
    TestTrue(TEXT("Equinox"),T->SunElevation>85.);
    T->Clock.TimeScale=30;
    T->Advance(2);
    TestEqual(TEXT("Scale"),(T->Clock.DateTimeUTC-Noon).GetTotalSeconds(),60.);
    T->Clock.TimeScale=-60;
    T->Advance(1);
    TestTrue(TEXT("Rewind"),T->Clock.DateTimeUTC==Noon);
    auto* Cloud=NewObject<UWeatherCloudComponent>();
    Cloud->Advance(FVector(3,0,0),10.);
    Cloud->Advance(FVector(-1,0,0),1.);
    TestEqual(TEXT("Integrated transport"),Cloud->AdvectionM.X,29.);
    auto* Flash=NewObject<UWeatherLightningComponent>();
    Flash->Reset(490);
    const float Threshold=Flash->Threshold;
    Flash->Reset(490);
    TestEqual(TEXT("Repeat seed"),Flash->Threshold,Threshold);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDWWorld,"DynamicWeather.World",DWTest::Flags)
bool FDWWorld::RunTest(const FString&)
{
    auto* W=DWTest::GameWorld();
    if (!W) return false;
    auto* Sub=W->GetSubsystem<UDynamicWeatherSubsystem>();
    auto* A=Sub->GetWeatherActor();
    if (!TestNotNull(TEXT("WeatherLab actor"),A)) return false;
    TestNotNull(TEXT("Cloud MID"),A->Cloud->Instance.Get());
    TestNotNull(TEXT("Voxel field"),A->Cloud->Field.Get());
    auto* Input=W->SpawnActor<AWeatherFeed>();
    Input->Input=EWeatherInput::Simulator;
    TestTrue(TEXT("JSON received"),Input->SubmitJson(TEXT("{\"cloudCoverage\":0.65,\"rainRateMMPerHour\":3.5}")));
    FWeatherState Out;
    EWeatherSource Origin;
    auto Read=[&](){return IWeatherProvider::Execute_SampleWeather(Input,A->Time->Clock.DateTimeUTC,A->Time->Location,Out,Origin);};
    TestTrue(TEXT("Input values"),Read() && Out.CloudCoverage==.65f && Out.RainRateMMPerHour==3.5f && Origin==EWeatherSource::Simulator);
    TestFalse(TEXT("Pending consumed"),Read());
    TestFalse(TEXT("Reject unrelated input"),Input->SubmitJson(TEXT("{\"error\":404}")));
    Input->Input=EWeatherInput::Procedural;
    Read();
    float Sample=Out.CloudCoverage;
    TestTrue(TEXT("Stable procedural weather"),Read() && Out.CloudCoverage==Sample);
    Input->Destroy();
    TInlineComponentArray<UNiagaraComponent*> FX(A);
    TestEqual(TEXT("Two precipitation systems"),FX.Num(),2);
    for (auto* System:FX) TestTrue(TEXT("Niagara asset"),System->GetAsset() && System->GetAsset()->IsValid());
    auto* Other=UWorld::CreateWorld(EWorldType::Game,false);
    if (auto* Second=Other->GetSubsystem<UDynamicWeatherSubsystem>())
    {
        Second->Register(A);
        TestTrue(TEXT("World registry isolation"),Second!=Sub && !Second->GetWeatherActor());
    }
    else AddError(TEXT("Missing second world subsystem"));
    Other->DestroyWorld(false);
    FWeatherState Saved=A->GetWeatherState(), Rain=Saved;
    Rain.CloudCoverage=.95f;
    Rain.CloudDensity=.9f;
    Rain.RainRateMMPerHour=20;
    A->SetWeatherState(Rain,4);
    A->AdvanceWeather(2.5);
    auto Before=A->GetWeatherState();
    A->SetWeatherState(Saved,2);
    TestEqual(TEXT("No jump on retarget"),A->GetWeatherState().RainRateMMPerHour,Before.RainRateMMPerHour);
    A->SetWeatherState(Rain);
    TestTrue(TEXT("Sky open"),!A->IsLocationSheltered(FVector(0,0,200)));
    const FVector OriginPoint(0,0,200);
    auto* Zone=W->SpawnActor<AWeatherZone>(OriginPoint,FRotator::ZeroRotator);
    Zone->bBlockPrecipitation=true;
    Zone->VisibilityM=120;
    Zone->TemperatureOffsetC=-4;
    Zone->WindOffsetMPS=FVector(0,0,8);
    Zone->RefreshZone();
    TestTrue(TEXT("Local fog"),A->GetWeatherAtLocation(OriginPoint).VisibilityM<120);
    TestTrue(TEXT("Blocking zone"),A->IsLocationSheltered(OriginPoint));
    TestTrue(TEXT("Local updraft"),A->GetWindVelocityAtLocation(OriginPoint).Z>6);
    Zone->Destroy();
    TestFalse(TEXT("Removed zone"),A->IsLocationSheltered(OriginPoint));
    TestTrue(TEXT("Below canopy"),A->IsLocationSheltered(FVector(900,1000,165)));
    TestEqual(TEXT("Sheltered rate"),A->GetPrecipitationAtLocation(FVector(900,1000,165)),0.f);
    float MaxDensity=0,MaxRain=0;
    for (int X=0; X<20; ++X)
    {
        MaxDensity=FMath::Max(MaxDensity,A->GetCloudDensityAtLocation(FVector(X*100000.,0,(Rain.CloudBaseHeightM+.36*Rain.CloudThicknessM)*100)));
        MaxRain=FMath::Max(MaxRain,A->GetPrecipitationAtLocation(FVector(X*100000.,0,200)));
    }
    TestTrue(TEXT("Volume and precipitation"),MaxDensity>.01 && MaxRain>0);
    TestEqual(TEXT("Above layer"),A->GetCloudDensityAtLocation(FVector(0,0,2500000)),0.f);
    TestTrue(TEXT("Shear"),!A->GetWindVelocityAtLocation(FVector(0,0,100000)).Equals(A->GetWindVelocityAtLocation(FVector(100,0,0))));
    A->SetWeatherState(Saved);
    return true;
}

class FDWCameraSteps : public IAutomationLatentCommand
{
    int Index=0;
    double Next=0;
    double WaitStart=0;
    bool bFlight=false;
    double FlightStart=0;
    FWeatherState Original;
    FWeatherTime SavedClock;
    FWeatherAccumulation Film;
    TWeakObjectPtr<AActor> OriginalView;
    TWeakObjectPtr<ACameraActor> Cam;
    FAutomationTestBase* Test;
public:
    explicit FDWCameraSteps(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        UWorld* W=DWTest::GameWorld();
        if (!W || !W->GetFirstPlayerController())
        {
            Test->AddError(TEXT("Preview requires a player controller"));
            return true;
        }
        auto* PC=W->GetFirstPlayerController();
        auto* A=W->GetSubsystem<UDynamicWeatherSubsystem>()->GetWeatherActor();
        if (!A) { Test->AddError(TEXT("Use WeatherLab")); return true; }
        const bool Capture=FParse::Param(FCommandLine::Get(),TEXT("DWShots"));
        const double Now=FPlatformTime::Seconds();
        if (bFlight && Cam.IsValid()) Cam->SetActorLocation(FVector((Now-FlightStart)*25000,0,205000));
        if (Now<Next) return false;
        if (Index==0 && Capture && A->Cloud->CloudMaterial && A->Cloud->CloudMaterial->IsCompiling())
        {
            if (!WaitStart) WaitStart=Now;
            if (Now-WaitStart<180.) return false;
            Test->AddError(TEXT("Cloud shader warmup timed out"));
            return true;
        }
        if (Index==0)
        {
            Original=A->GetWeatherState();
            SavedClock=A->Time->Clock;
            Film=A->Environment->Accumulation;
            OriginalView=PC->GetViewTarget();
        }
        struct FShot { const TCHAR* Name; const TCHAR* Preset; float Hour, Height, Pitch; };
        constexpr FShot Shots[]={
            {TEXT("Day"),TEXT("PartlyCloudy"),14,2,23},
            {TEXT("Inside"),TEXT("Overcast"),12,3450,5},
            {TEXT("Above"),TEXT("Cloudy"),11,4500,-29},
            {TEXT("Dusk"),TEXT("PartlyCloudy"),18.55,2,9},
            {TEXT("Rain"),TEXT("Rain"),12,2,-12},
            {TEXT("Snow"),TEXT("Snow"),11,2,1},
            {TEXT("Night"),TEXT("Clear"),23,2,25},
            {TEXT("Clear"),TEXT("Clear"),11,2,19},
            {TEXT("Rays"),TEXT("PartlyCloudy"),16,2,22},
            {TEXT("Shower"),TEXT("HeavyRain"),12,2,-14},
            {TEXT("Covered"),TEXT("HeavyRain"),12,2,-8},
            {TEXT("RainShaft"),TEXT("Rain"),12,550,-16},
            {TEXT("Fog"),TEXT("DenseFog"),12,2,0},
            {TEXT("Flight"),TEXT("PartlyCloudy"),14,2050,2},
            {TEXT("Storm"),TEXT("Thunderstorm"),16,2,17}
        };
        if (Index>=UE_ARRAY_COUNT(Shots)*2)
        {
            PC->SetViewTarget(OriginalView.IsValid() ? OriginalView.Get() : PC->GetPawn());
            A->Time->Clock=SavedClock;
            A->Environment->Accumulation=Film;
            A->SetWeatherState(Original);
            if (Cam.IsValid()) Cam->Destroy();
            return true;
        }
        const auto& Shot=Shots[Index/2];
        if (Index++%2==0)
        {
            const FString Path=FString(TEXT("/DynamicWeather/Presets/WP_"))+Shot.Preset;
            UWeatherPreset* Preset=LoadObject<UWeatherPreset>(nullptr,*Path);
            Test->TestNotNull(Shot.Preset,Preset);
            A->SetWeatherPreset(Preset,0);
            A->SetTimeOfDay(Shot.Hour);
            if (!Cam.IsValid()) Cam=W->SpawnActor<ACameraActor>();
            const FName ID(Shot.Name);
            const bool Covered=ID==TEXT("Covered");
            if (Covered || ID==TEXT("Night")) A->Precipitation->LensWater=0;
            if (ID==TEXT("Shower")) A->Environment->Accumulation.Integrate(Preset->State,360);
            bFlight=ID==TEXT("Flight");
            FlightStart=Now;
            const FRotator Look=ID==TEXT("Rays") ? A->Time->ToSun.Rotation() : FRotator(Shot.Pitch,Shot.Hour>17 ? 172 : 0,0);
            Cam->SetActorLocationAndRotation(Covered ? FVector(900,1000,165) : FVector(0,0,Shot.Height*100.),Look);
            PC->SetViewTarget(Cam.Get());
            if (Capture) Next=Now+(Index==1 ? 4. : 2.5);
        }
        else if (Capture)
        {
            if (FName(Shot.Name)==TEXT("Shower") && A->Quality>=EWeatherQuality::High)
                Test->TestTrue(TEXT("Impact render target allocated"),A->Precipitation->RippleHeight!=nullptr);
            if (FName(Shot.Name)==TEXT("Storm")) A->TriggerLightning(FVector(90000,0,0));
            FTextureMemoryStats Memory;
            RHIGetTextureMemoryStats(Memory);
            UE_LOG(LogTemp,Display,TEXT("DW profile %s game %.2f ms GPU %.2f ms texture %.1f MiB"),Shot.Name,
                FPlatformTime::ToMilliseconds(GGameThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
                (Memory.StreamingMemorySize+Memory.NonStreamingMemorySize)/1048576.);
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/(FString(TEXT("DW"))+Shot.Name+TEXT(".png")),false,false);
            Next=Now+.2;
        }
        return false;
    }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDWPreview,"DynamicWeather.Preview",DWTest::Flags)
bool FDWPreview::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDWCameraSteps>(this));
    return true;
}
#endif
