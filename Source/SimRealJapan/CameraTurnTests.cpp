#include "RideGameMode.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Cesium3DTileset.h"
#include <Cesium3DTilesSelection/Tileset.h>
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "JapanNavigator.h"
#include "Misc/AutomationTest.h"
#include "RenderTimer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraTurnTest,"SimRealJapan.Performance.CameraTurn",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

namespace
{
struct FTurnFrames
{
    TArray<float> Frame,Game,Render,Gpu;
    float MinProgress = 100.f;

    void Add(double Milliseconds)
    {
        Frame.Add(Milliseconds);
        Game.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
        Render.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
        Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
    }

    void Report(const TCHAR* Label, FAutomationTestBase& Test)
    {
        if (!Test.TestTrue(TEXT("Samples collected"),Frame.Num()>0)) return;
        auto P95 = [](TArray<float>& Samples) {
            Samples.Sort();
            return Samples[FMath::CeilToInt(.95*Samples.Num())-1];
        };
        double Total = 0.;
        int32 Slow = 0;
        for (float Value : Frame)
        {
            Total += Value;
            if (Value > 33.333f) ++Slow;
        }
        const float Wall = P95(Frame);
        Test.AddInfo(FString::Printf(TEXT("TurnBench %s n=%d fps=%.1f p95=%.2f max=%.2f >33ms=%d game95=%.2f render95=%.2f gpu95=%.2f minLoad=%.1f%%"),
            Label,Frame.Num(),Frame.Num()*1000./Total,Wall,Frame.Last(),Slow,P95(Game),P95(Render),P95(Gpu),MinProgress));
    }
};

class FMeasureTurns final : public IAutomationLatentCommand
{
    TWeakObjectPtr<ARideController> Controller;
    FAutomationTestBase& Test;
    FRotator Start;
    TArray<TWeakObjectPtr<ACesium3DTileset>> Layers;
    FTurnFrames Stationary,FirstTurn,Repeat;
    double Last = 0., Elapsed = 0.;

public:
    FMeasureTurns(ARideController* PC, FAutomationTestBase& Owner)
        : Controller(PC), Test(Owner), Start(PC->GetControlRotation())
    {
        int32 Width, Height;
        PC->GetViewportSize(Width,Height);
        Test.AddInfo(FString::Printf(TEXT("TurnBench viewport %dx%d"),Width,Height));
        for (TActorIterator<ACesium3DTileset> It(PC->GetWorld()); It; ++It)
        {
            if (It->IsHidden()) continue;
            Layers.Add(*It);
            Test.AddInfo(FString::Printf(TEXT("TurnBench layer %s SSE=%.1f cache=%lldMiB loads=%d frustum=%d siblings=%d"),
                *It->GetName(),It->GetMaximumScreenSpaceError(),It->MaximumCachedBytes>>20,
                It->MaximumSimultaneousTileLoads,It->EnableFrustumCulling,It->PreloadSiblings));
        }
    }

    bool Update() override
    {
        ARideController* PC = Controller.Get();
        if (!PC) { Test.AddError(TEXT("Controller lost")); return true; }
        const double Now = FPlatformTime::Seconds();
        const double Delta = Last ? Now-Last : 0.;
        Last = Now;
        Elapsed += Delta;
        // 2秒静止後、1秒で180度回転・1秒待機を4回繰り返す。
        const double T = Elapsed-2.;
        const int32 Pass = FMath::FloorToInt(FMath::Max(0.,T)/2.);
        if (Pass >= 4)
        {
            for (const auto& WeakLayer : Layers)
                if (auto* Layer = WeakLayer.Get())
                    if (auto* Tiles = Layer->GetTileset())
                        Test.AddInfo(FString::Printf(TEXT("TurnBench %s resident %lld MiB tiles %d budget %.2f load %.1f%%"),
                            *Layer->GetName(),Tiles->getTotalDataBytes()>>20,Tiles->getNumberOfTilesLoaded(),
                            Tiles->getOptions().mainThreadLoadingTimeLimit,Layer->GetLoadProgress()));
            PC->SetControlRotation(Start);
            Stationary.Report(TEXT("still"),Test);
            FirstTurn.Report(TEXT("first"),Test);
            Repeat.Report(TEXT("repeat"),Test);
            return true;
        }
        const double Phase = T-2.*Pass;
        if (T >= 0.)
        {
            FRotator View = Start;
            const double Alpha = FMath::Min(1.,Phase);
            View.Yaw += 180.*(Pass%2 ? 1.-Alpha : Alpha);
            PC->SetControlRotation(View);
        }
        if (Delta>0. && (T<0. || Phase<1.3))
        {
            FTurnFrames& Frames = T<0. ? Stationary : Pass==0 ? FirstTurn : Repeat;
            Frames.Add(Delta*1000.);
            for (const auto& Layer : Layers)
                if (Layer.IsValid()) Frames.MinProgress = FMath::Min(Frames.MinProgress,Layer->GetLoadProgress());
        }
        return false;
    }
};
}

bool FCameraTurnTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
    {
        if (!Context.World() || !Context.World()->IsGameWorld()) continue;
        auto* PC = Cast<ARideController>(Context.World()->GetFirstPlayerController());
        if (!PC || !PC->Navigator->bExploring || PC->IsDriving() || PC->IsPlacing()
            || PC->IsSelecting() || PC->WeatherOpen() || PC->Navigator->bOpen) continue;
        FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FMeasureTurns>(PC,*this));
        return true;
    }
    AddError(TEXT("Start in the streamed free view on TokyoStation"));
    return false;
}
#endif
