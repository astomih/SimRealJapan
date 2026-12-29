#if WITH_DEV_AUTOMATION_TESTS
#include "DynamicWeatherSubsystem.h"
#include "Tests/AutomationEditorCommon.h"
#include "Editor.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/VolumetricCloudComponent.h"

namespace
{
class FDWVerifyPlay : public IAutomationLatentCommand
{
    FAutomationTestBase* Test;
    const double Start=FPlatformTime::Seconds();
public:
    explicit FDWVerifyPlay(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        UWorld* World=GEditor->PlayWorld;
        if (!World || !World->HasBegunPlay())
        {
            if (FPlatformTime::Seconds()-Start<60.) return false;
            Test->AddError(TEXT("PIE startup timeout"));
            return true;
        }
        auto* Sub=World->GetSubsystem<UDynamicWeatherSubsystem>();
        auto* Actor=Sub ? Sub->GetWeatherActor() : nullptr;
        if (!Test->TestNotNull(TEXT("PIE weather actor"),Actor)) return true;
        Test->TestTrue(TEXT("Independent PIE world"),Actor->GetWorld()==World && World->WorldType==EWorldType::PIE);
        Test->TestTrue(TEXT("Cloud on blank map"),Actor->Cloud->Instance && Actor->Volume->IsVisible());
        Actor->SetTimeOfDay(12);
        const auto Noon=Actor->Sun->GetComponentRotation();
        Actor->SetTimeOfDay(0);
        Test->TestFalse(TEXT("Sun moved"),Actor->Sun->GetComponentRotation().Equals(Noon));
        return true;
    }
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDWEmptyPIE,"DynamicWeather.EmptyPIE",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDWEmptyPIE::RunTest(const FString&)
{
    auto* EditorWorld=FAutomationEditorCommonUtils::CreateNewMap();
    if (!TestNotNull(TEXT("Empty map"),EditorWorld)) return false;
    auto* A=EditorWorld->SpawnActor<ADynamicWeatherActor>();
    if (!TestNotNull(TEXT("Single actor"),A)) return false;
    A->SetTimeOfDay(14.f);
    ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FDWVerifyPlay>(this));
    ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    return true;
}
#endif
