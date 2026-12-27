#include "CesiumClipPrism.h"

#include "CesiumGeoreference.h"
#include "Cesium3DTileset.h"
#include "Components/PrimitiveComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#if WITH_EDITOR
#include "DrawDebugHelpers.h"
#endif

namespace
{
constexpr int32 MaxPrisms = 4;
constexpr int32 MaxVertices = 32;
constexpr int32 VectorsPerPrism = 4 + MaxVertices / 2;

void RefreshShadows(UWorld* World)
{
    // MPC updates change the pixel mask without notifying cached virtual shadow maps.
    // Re-register only the rendering proxies belonging to the affected tilesets.
    for (TActorIterator<ACesium3DTileset> It(World); It; ++It)
    {
        auto IsPrism = [](UMaterialInterface* M)
        {
            return M && M->GetOutermost()->GetName().StartsWith(TEXT("/Game/CesiumClip/"));
        };
        if (!IsPrism(It->GetMaterial()) && !IsPrism(It->GetTranslucentMaterial()) && !IsPrism(It->GetWaterMaterial())) continue;
        TInlineComponentArray<UPrimitiveComponent*> Primitives(*It);
        for (UPrimitiveComponent* Mesh : Primitives)
        {
            if (Mesh->IsRegistered() && Mesh->IsVisible() && Mesh->CastShadow) Mesh->MarkRenderStateDirty();
        }
    }
}

struct FPrismFrame
{
    FVector Anchor;
    FVector East, South, Up;
    double Lower, Upper;
    double UnitsPerMeter;
    TArray<FVector2D, TInlineAllocator<MaxVertices>> Points;

    const TCHAR* Read(ACesiumClipPrism& Prism)
    {
        const int32 Count = Prism.Polygon->GetNumberOfSplinePoints();
        if (Count < 3 || Count > MaxVertices) return TEXT("Use 3 to 32 vertices");
        if (!FMath::IsFinite(Prism.LowerHeightMeters) || !FMath::IsFinite(Prism.UpperHeightMeters)
            || Prism.LowerHeightMeters >= Prism.UpperHeightMeters) return TEXT("Lower height must be below upper height");

        ACesiumGeoreference* Geo = Prism.GlobeAnchor->ResolveGeoreference();
        if (!IsValid(Geo) || Geo->GetScale() <= 0) return TEXT("Missing georeference");
        Anchor = Prism.GetActorLocation();
        const FMatrix Basis = Geo->ComputeEastSouthUpToUnrealTransformation(Anchor);
        East = Basis.GetUnitAxis(EAxis::X);
        South = Basis.GetUnitAxis(EAxis::Y);
        Up = Basis.GetUnitAxis(EAxis::Z);
        UnitsPerMeter = Geo->GetScale();
        const double Reference = Prism.bUseEllipsoidHeight
            ? Geo->TransformUnrealPositionToLongitudeLatitudeHeight(Anchor).Z : 0.;
        Lower = Prism.LowerHeightMeters - Reference;
        Upper = Prism.UpperHeightMeters - Reference;
        // A straight prism uses the local tangent plane. Spline point altitudes
        // do not tilt either end cap, even for a sloping footprint.
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector D = (Prism.Polygon->GetLocationAtSplinePoint(I, ESplineCoordinateSpace::World) - Anchor) / UnitsPerMeter;
            Points.Emplace(D.Dot(East), D.Dot(South));
        }
        double Area = 0.;
        for (int32 I = 0; I < Count; ++I) Area += Points[I] ^ Points[(I+1) % Count];
        return FMath::Abs(Area) < 1.e-6 ? TEXT("Footprint has no area") : nullptr;
    }

    void Pack(FLinearColor* Row, bool bKeep) const
    {
        auto Vector = [](FVector V, double W) { return FLinearColor(V.X, V.Y, V.Z, W); };
        double RadiusSquared = 0;
        for (int32 I = 0; I < Points.Num(); I += 2)
        {
            const FVector2D A = Points[I];
            const FVector2D B = I+1 < Points.Num() ? Points[I+1] : FVector2D::ZeroVector;
            Row[4+I/2] = FLinearColor(A.X, A.Y, B.X, B.Y);
            RadiusSquared = FMath::Max3(RadiusSquared, A.SizeSquared(), B.SizeSquared());
        }
        Row[0] = Vector(Anchor, bKeep ? -Points.Num() : Points.Num());
        Row[1] = Vector(East / UnitsPerMeter, Lower);
        Row[2] = Vector(South / UnitsPerMeter, Upper);
        Row[3] = Vector(Up / UnitsPerMeter, RadiusSquared);
    }

#if WITH_EDITOR
    void Highlight(UWorld* World, FColor Color) const
    {
        const FVector Offset = Up * (Upper - Lower) * UnitsPerMeter;
        auto Base = [&](const FVector2D& P) { return Anchor + (P.X*East + P.Y*South + Lower*Up) * UnitsPerMeter; };
        FVector A = Base(Points.Last());
        for (const FVector2D& P : Points)
        {
            const FVector B = Base(P);
            DrawDebugLine(World, A, B, Color, false, 0, SDPG_Foreground, 2);
            DrawDebugLine(World, A+Offset, B+Offset, Color, false, 0, SDPG_Foreground, 2);
            DrawDebugLine(World, A, A+Offset, Color, false, 0, SDPG_Foreground, 2);
            A = B;
        }
    }
#endif
};
}

bool UTileClipSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Editor || Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId UTileClipSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UTileClipSubsystem, STATGROUP_Tickables);
}

void UTileClipSubsystem::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);
    UWorld* World = GetWorld();
    if (World->GetNetMode() == NM_DedicatedServer) return;

    FLinearColor Values[VectorsPerPrism * MaxPrisms];
    FMemory::Memzero(Values);
    int32 Slot = 0;
    for (TActorIterator<ACesiumClipPrism> It(World); It; ++It)
    {
        ACesiumClipPrism& Prism = **It;
        FPrismFrame Frame;
        if (const TCHAR* Error = Frame.Read(Prism))
        {
            Prism.ClipStatus = Error;
            continue;
        }
#if WITH_EDITOR
        if (World->WorldType == EWorldType::Editor && Prism.IsSelected())
            Frame.Highlight(World, !Prism.bClipEnabled ? FColor::Silver : Prism.bKeepInside ? FColor::Green : FColor::Orange);
#endif
        if (!Prism.bClipEnabled)
        {
            Prism.ClipStatus = TEXT("Disabled");
            continue;
        }
        if (Slot >= MaxPrisms)
        {
            Prism.ClipStatus = TEXT("Ignored: maximum 4 active prisms per world");
            continue;
        }
        Frame.Pack(Values + VectorsPerPrism * Slot++, Prism.bKeepInside);
        Prism.ClipStatus = Prism.bKeepInside ? TEXT("Keep inside") : TEXT("Cut inside");
    }

    // Batch shadow invalidations while dragging handles. The visible mask still updates every frame.
    const double Now = FPlatformTime::Seconds();
    if (ShadowRefreshTime > 0 && Now >= ShadowRefreshTime)
    {
        RefreshShadows(World);
        ShadowRefreshTime = 0;
    }
    if (Slot == 0 && LastValues.IsEmpty()) return;
    if (!Parameters)
        Parameters = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/CesiumClip/MPC_Prism.MPC_Prism"));
    if (!Parameters || Parameters->VectorParameters.Num() != UE_ARRAY_COUNT(Values)) return;
    UMaterialParameterCollectionInstance* Instance = World->GetParameterCollectionInstance(Parameters);
    if (!Instance) return;
    if (!LastValues.IsEmpty() && FMemory::Memcmp(LastValues.GetData(), Values, sizeof(Values)) == 0) return;
    for (int32 I = 0; I < UE_ARRAY_COUNT(Values); ++I)
    {
        if (LastValues.IsEmpty() || LastValues[I] != Values[I])
            Instance->SetVectorParameterValue(Parameters->VectorParameters[I].ParameterName, Values[I]);
    }
    LastValues.Reset();
    if (Slot != 0) LastValues.Append(Values, UE_ARRAY_COUNT(Values));
    ShadowRefreshTime = Now + 0.15;
}
