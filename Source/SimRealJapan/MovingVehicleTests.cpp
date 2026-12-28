#include "MovingVehicle.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMovingVehicleTest, "SimRealJapan.Vehicles.Motion",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FMovingVehicleTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld()) World = Context.World();
    if (!TestNotNull(TEXT("Run in game"), World)) return false;

    struct FCase { const TCHAR* Name; int32 Count; };
    for (const auto& Spec : {FCase{TEXT("Kei"),4}, FCase{TEXT("Train"),4}, FCase{TEXT("Ferry"),3}, FCase{TEXT("Jet"),8}})
    {
        const FString Path = FString::Printf(TEXT("/Game/Vehicles/BP_%s.BP_%s_C"), Spec.Name, Spec.Name);
        UClass* Type = LoadClass<AMovingVehicle>(nullptr, *Path);
        if (!TestNotNull(Path, Type)) continue;
        AMovingVehicle* Actor = World->SpawnActor<AMovingVehicle>(Type, FVector(0,0,500000), FRotator(0,37,0));
        if (!TestNotNull(TEXT("Spawn"), Actor)) continue;
        TestTrue(TEXT("Stationary body"), IsValid(Actor->Body->GetStaticMesh()));
        TestEqual(TEXT("Rotor count"), Actor->Rotors.Num(), Spec.Count);
        TInlineComponentArray<UStaticMeshComponent*> Components(Actor);
        Components.Remove(Actor->Body);
        TestEqual(TEXT("Component count"), Components.Num(), Spec.Count);
        auto CheckPose = [&](double Travel, double Time)
        {
            for (const auto& Rotor : Actor->Rotors)
            {
                UStaticMeshComponent** Found = Components.FindByPredicate(
                    [&](UStaticMeshComponent* Part) { return Part->GetStaticMesh() == Rotor.Mesh; });
                if (!TestNotNull(TEXT("Part mesh"), Rotor.Mesh.Get()) || !TestNotNull(TEXT("Part component"), Found)) continue;
                const double Turns = Rotor.TurnsPerMetre != 0 ? Travel * Rotor.TurnsPerMetre : Time * Rotor.IdleRPM / 60;
                const FQuat Expected(Rotor.Axis, UE_TWO_PI * Turns);
                TestTrue(Rotor.Mesh->GetName()+TEXT(" spin"), (*Found)->GetRelativeRotation().Quaternion().Equals(Expected,1.e-5));
                TestTrue(TEXT("Stationary pivot"), (*Found)->GetRelativeLocation().Equals(Rotor.PivotCm,.01));
            }
        };
        Actor->CruiseSpeedKmh = 3.6;
        Actor->Tick(.25f);
        CheckPose(.25,.25);
        Actor->CruiseSpeedKmh = 0;
        Actor->Tick(.125f);
        CheckPose(.25,.375);
        Actor->EngineSpeedScale = 0;
        Actor->AddActorWorldOffset(-Actor->GetActorForwardVector()*25);
        Actor->Tick(.25f);
        CheckPose(0,.375);
        Actor->AddActorWorldOffset(Actor->GetActorRightVector() * 50);
        Actor->Tick(.25f);
        CheckPose(0,.375);
        Actor->AddActorWorldOffset(Actor->GetActorForwardVector() * 550);
        Actor->ResetTravel();
        Actor->Tick(.25f);
        CheckPose(0,.375);
        Actor->SetActorScale3D(FVector(2.));
        Actor->CruiseSpeedKmh = -7.2;
        Actor->Tick(.25f);
        CheckPose(-.25,.375);
        if (FString(Spec.Name) == TEXT("Jet"))
        {
            Actor->bWheelsOnGround = false;
            Actor->EngineSpeedScale = 2.;
            Actor->Tick(.125f);
            CheckPose(-.25,.625);
        }
        Actor->Destroy();
    }
    return true;
}
#endif
