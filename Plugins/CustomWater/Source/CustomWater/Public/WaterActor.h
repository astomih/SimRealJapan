#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CustomWaterMeshComponent.h"
#include "OceanFFTCalculator.h"
#include "Engine/DataTable.h"
#include "WaterActor.generated.h"

class UNiagaraComponent;

USTRUCT(BlueprintType)
struct CUSTOMWATER_API FOceanSeaState : public FTableRowBase
{
    GENERATED_BODY()

    /** Significant wave height in metres. Zero produces a calm sea. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves", meta=(DisplayName="Hs (m)", ClampMin="0", ClampMax="30"))
    float Hs = 1.5f;

    /** Spectral peak period in seconds, not the significant wave period. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves", meta=(DisplayName="Tp (s)", ClampMin="1", ClampMax="25"))
    float Tp = 6.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves", meta=(ClampMin="1", ClampMax="10"))
    float Gamma = 3.3f;

    /** Where waves come FROM, clockwise from true north. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves", meta=(DisplayName="Wave From (deg)", ClampMin="0", ClampMax="360"))
    float FromDegrees = 90.0f;

    bool IsValidState() const;
};

UCLASS(BlueprintType)
class CUSTOMWATER_API AWaterActor : public AActor
{
	GENERATED_BODY()

public:
	AWaterActor();
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Ocean", meta=(ShowOnlyInnerProperties))
    FOceanSeaState SeaState;

    /** Apply a peak-period sea state. Invalid reports leave the last valid state intact. */
    UFUNCTION(BlueprintCallable, Category="Ocean")
    bool SetSeaState(const FOceanSeaState& State);

    /** Input period is significant wave period. Supply a product-specific Tp/Ts ratio.
     * Bearing is clockwise from north. Set bDirectionIsTo for propagation arrows. */
    UFUNCTION(BlueprintCallable, Category="Ocean", meta=(DisplayName="Apply JMA Wave Report"))
    bool ApplyJmaWaveReport(float HsMeters, float SignificantPeriodSeconds, float BearingDegrees,
                            bool bDirectionIsTo, float TpOverTs, float Gamma = 3.3f);

    virtual bool ShouldTickIfViewportsOnly() const override;

protected:
	virtual void BeginPlay() override;

public:
	UPROPERTY(VisibleAnywhere, Category = Water, BlueprintReadOnly)
	UCustomWaterMeshComponent* WaterMesh;

	UPROPERTY(EditAnywhere, Category = Rendering)
	TObjectPtr<UMaterialInterface> WaterMaterial;

	UPROPERTY(Category = Debug, VisibleInstanceOnly, Transient, NonPIEDuplicateTransient, TextExportTransient, meta = (DisplayAfter = "WaterMaterial"))
	TObjectPtr<UMaterialInstanceDynamic> WaterMID;

	FOceanFFTCalculator FFTCalculator;

    /** World-space water height in centimetres, using the last completed FFT. */
    double SurfaceZAt(const FVector& WorldPoint);

	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = Rendering)
	UMaterialInstanceDynamic* GetWaterMaterialInstance();

	UFUNCTION(BlueprintCallable, Category = Rendering)
	void CreateOrUpdateWaterMID();

	EObjectFlags GetTransientMIDFlags() const;

	void Update();

#if WITH_EDITOR
	void OnActorSelectionChanged(const TArray<UObject*>& NewSelection, bool bForceRefresh);

	virtual void PostEditMove(bool bFinished) override;
	virtual void PostEditUndo() override;
	virtual void PostEditImport() override;

	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
private:
    TWeakObjectPtr<UNiagaraComponent> WaveComponent;
    FOceanSeaState Applied;
    bool bInitialized = false;
    FVector4 SpectrumParameters;
    void UpdateSpectrum();
};
