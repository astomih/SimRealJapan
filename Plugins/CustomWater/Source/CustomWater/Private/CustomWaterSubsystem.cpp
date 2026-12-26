#include "CustomWaterSubsystem.h"
#include "WaterActor.h"
#include "EngineUtils.h"

void UCustomWaterSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	for (AWaterActor* WaterActor : TActorRange<AWaterActor>(GetWorld()))
	{
		if (WaterActor)
		{
			WaterActor->Update();
		}
	}
}

TStatId UCustomWaterSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UCustomWaterSubsystem, STATGROUP_Tickables);
}
