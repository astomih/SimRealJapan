#include "DynamicWeatherSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl,DynamicWeather)

#if !UE_BUILD_SHIPPING
namespace
{
void SetWeatherFromConsole(const TArray<FString>& Args,UWorld* World)
{
    if (!World || Args.Num()<2) return;
    auto* Sub=World->GetSubsystem<UDynamicWeatherSubsystem>();
    auto* A=Sub ? Sub->GetWeatherActor() : nullptr;
    if (!A) return;
    const FName Key(*Args[0]);
    if (Key==TEXT("preset"))
    {
        const FString Path=TEXT("/DynamicWeather/Presets/WP_")+Args[1];
        if (auto* P=LoadObject<UWeatherPreset>(nullptr,*Path))
            A->SetWeatherPreset(P,Args.Num()>2 ? FCString::Atof(*Args[2]) : -1);
        return;
    }
    float Value;
    if (!LexTryParseString(Value,*Args[1])) return;
    if (Key==TEXT("time")) A->SetTimeOfDay(Value);
    else if (Key==TEXT("scale")) A->SetTimeScale(Value);
    else if (Key==TEXT("cloud")) A->SetCloudCoverage(Value);
    else if (Key==TEXT("rain")) A->SetRainRate(Value);
    else if (Key==TEXT("visibility")) A->SetVisibility(Value);
    else if (Key==TEXT("temperature")) A->SetTemperature(Value);
    else if (Key==TEXT("overlay")) A->Overlay=EWeatherOverlay(FMath::Clamp(int(Value),0,2));
    else if (Key==TEXT("debug")) A->bDebug=Value!=0;
    else if (Key==TEXT("wind") && Args.Num()>=4)
        A->SetWindVelocity(FVector(Value,FCString::Atod(*Args[2]),FCString::Atod(*Args[3])));
}
FAutoConsoleCommandWithWorldAndArgs Command(TEXT("dw.weather"),
    TEXT("dw.weather preset Rain 10 | time | scale | rain | cloud | visibility | temperature | debug | overlay 0/1/2 | wind x y z"),
    FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetWeatherFromConsole));
}
#endif
