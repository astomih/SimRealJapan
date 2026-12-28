#include "WaterActor.h"
#include "CustomWaterUtils.h"
#include "NiagaraActor.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Engine/Level.h"

bool FOceanSeaState::IsValidState() const
{
    return Hs >= 0 && Hs <= 30 && Tp >= 1 && Tp <= 25 && Gamma >= 1 && Gamma <= 10
        && FromDegrees >= 0 && FromDegrees <= 360;
}

bool AWaterActor::SetSeaState(const FOceanSeaState& State)
{
    if (!State.IsValidState()) return false;
    SeaState = State;
    UpdateSpectrum();
    return true;
}

bool AWaterActor::ApplyJmaWaveReport(float HsMeters, float SignificantPeriodSeconds,
    float BearingDegrees, bool bDirectionIsTo, float TpOverTs, float Gamma)
{
    if (!(BearingDegrees >= 0 && BearingDegrees <= 360 && TpOverTs > 0
        && SignificantPeriodSeconds > 0)) return false;
    FOceanSeaState State;
    State.Hs = HsMeters;
    State.Tp = SignificantPeriodSeconds * TpOverTs;
    State.Gamma = Gamma;
    State.FromDegrees = FMath::Fmod(BearingDegrees + (bDirectionIsTo ? 180.f : 0.f), 360.f);
    return SetSeaState(State);
}

void AWaterActor::UpdateSpectrum()
{
    if (!SeaState.IsValidState()) return;
    const bool bChanged = !bInitialized || SeaState.Hs != Applied.Hs || SeaState.Tp != Applied.Tp
        || SeaState.Gamma != Applied.Gamma || SeaState.FromDegrees != Applied.FromDegrees;
    if (bChanged)
    {
        if (WaterMesh && (!bInitialized || Applied.Hs != SeaState.Hs))
            WaterMesh->MarkWaterMeshGridDirty();
        Applied = SeaState;
        SpectrumParameters = FFTCalculator.Initialize(Applied.Hs, Applied.Tp, Applied.Gamma, Applied.FromDegrees);
        bInitialized = true;
    }
    else if (WaveComponent.IsValid()) return;

    // The simulation and its zone share a level, including in PIE and streamed worlds.
    if (!WaveComponent.IsValid() && !IsTemplate() && GetLevel())
    {
        for (AActor* Actor : GetLevel()->Actors)
        {
            ANiagaraActor* Niagara = Cast<ANiagaraActor>(Actor);
            if (!IsValid(Niagara)) continue;
            UNiagaraComponent* Component = Niagara->GetNiagaraComponent();
            if (Component && Component->GetAsset() &&
                Component->GetAsset()->GetPathName() == TEXT("/Game/Water/Effects/NS_OceanWater.NS_OceanWater"))
            {
                WaveComponent = Component;
                break;
            }
        }
    }
    if (UNiagaraComponent* Component = WaveComponent.Get())
    {
        // PopulateSpectrum receives the four JONSWAP values via the original float4 amplitude pin.
        Component->SetVariableVec4(TEXT("User.Amplitude"), SpectrumParameters);
        Component->SetVariableVec4(TEXT("User.PatchLength"), FVector4(10, 28, 432, 2000));
        Component->SetVariableFloat(TEXT("User.Gravity"), 9.8f);
        Component->SetVariableFloat(TEXT("User.DisplacementFactor"), 1.f);
        Component->ReinitializeSystem();
        UE_LOG(LogTemp, Display, TEXT("CustomWater JONSWAP: Hs=%.3fm Tp=%.3fs gamma=%.2f from=%.1f scale=%.4f"),
            Applied.Hs, Applied.Tp, Applied.Gamma, Applied.FromDegrees, SpectrumParameters.X);
    }
}

bool AWaterActor::ShouldTickIfViewportsOnly() const
{
    return GetWorld() && GetWorld()->WorldType == EWorldType::Editor;
}


#if WITH_EDITOR
#include "LevelEditor.h"
#endif

AWaterActor::AWaterActor()
{
	PrimaryActorTick.bCanEverTick = true;

	WaterMesh = CreateDefaultSubobject<UCustomWaterMeshComponent>(TEXT("WaterMesh"));
	SetRootComponent(WaterMesh);

#if WITH_EDITOR
	if (GIsEditor && !IsRunningCommandlet() && !IsTemplate())
	{
		FLevelEditorModule& LevelEditorModule = FModuleManager::LoadModuleChecked<FLevelEditorModule>("LevelEditor");
		LevelEditorModule.OnActorSelectionChanged().AddUObject(this, &AWaterActor::OnActorSelectionChanged);
	}
#endif
}

void AWaterActor::BeginPlay()
{
	Super::BeginPlay();
}

double AWaterActor::SurfaceZAt(const FVector& WorldPoint)
{
    const double Base = GetActorLocation().Z;
    if (!bInitialized) return Base;
    // Invert lateral displacement before looking up elevation at a fixed hull station.
    const FVector Offset = FFTCalculator.GetDisplacementAtPoint(WorldPoint);
    return Base + FFTCalculator.GetDisplacementAtPoint(WorldPoint - Offset).Z;
}

void AWaterActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateSpectrum();
    if (!bInitialized) return;
    FFTCalculator.Calculate(GetWorld());
	FFTCalculator.ShowDebugDisplacementPoints(GetWorld(), GetActorLocation());
}

UMaterialInstanceDynamic* AWaterActor::GetWaterMaterialInstance()
{
	CreateOrUpdateWaterMID();
	return WaterMID;
}

void AWaterActor::CreateOrUpdateWaterMID()
{
	if (GetWorld())
	{
		WaterMID = FCustomWaterUtils::GetOrCreateTransientMID(WaterMID, TEXT("WaterMID"), WaterMaterial, GetTransientMIDFlags());
	}
}

EObjectFlags AWaterActor::GetTransientMIDFlags() const
{
	return RF_Transient | RF_NonPIEDuplicateTransient | RF_TextExportTransient;
}

void AWaterActor::Update()
{
	if (WaterMesh)
	{
		WaterMesh->Update();
	}
}

#if WITH_EDITOR
void AWaterActor::OnActorSelectionChanged(const TArray<UObject*>& NewSelection, bool bForceRefresh)
{
	for (UObject* SelectedObject : NewSelection)
	{
		AActor* SelectedActor = Cast<AActor>(SelectedObject);

		if (SelectedActor == this)
		{
			WaterMesh->MarkWaterMeshGridDirty();
		}
	}
}

void AWaterActor::PostEditMove(bool bFinished)
{
	Super::PostEditMove(bFinished);

	WaterMesh->MarkWaterMeshGridDirty();
}

void AWaterActor::PostEditUndo()
{
	Super::PostEditUndo();

	WaterMesh->MarkWaterMeshGridDirty();
}

void AWaterActor::PostEditImport()
{
	Super::PostEditImport();

	WaterMesh->MarkWaterMeshGridDirty();
}

void AWaterActor::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);

	WaterMesh->MarkWaterMeshGridDirty();
}
#endif
