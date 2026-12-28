#include "VehicleTrails.h"
#include "FerryBuoyancy.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RenderUtils.h"
#include "WaterActor.h"

void UVehicleTrails::DetachWake()
{
    if (BoundWater.IsValid() && BoundWater->K2_GetTextureParameterValue(TEXT("HullWake")) == Wake)
    {
        BoundWater->SetVectorParameterValue(TEXT("WakeRegion"),FLinearColor::Black);
        BoundWater->SetTextureParameterValue(TEXT("HullWake"),nullptr);
    }
    BoundWater.Reset();
    Contact.Reset();
}

void UVehicleTrails::UpdateWake(double Dt,FVector P,FQuat Rotation,double Speed)
{
    for (FFoam& F : Foam)
    {
        F.Age += Dt;
        F.P += F.V * Dt;
        F.V *= FMath::Exp(-.12*Dt);
    }
    Foam.RemoveAllSwap([](const FFoam& F){ return F.Age >= F.Life; });
    const double V = FMath::Abs(Speed);
    if (V < .07 && Foam.IsEmpty())
    {
        if (BoundWater.IsValid()) DetachWake();
        return;
    }
    if (!Ocean.IsValid())
    {
        TActorIterator<AWaterActor> It(GetWorld());
        if (!It) return;
        Ocean = *It;
    }
    WakeTime += Dt;
    WakeDistance += Dt * V;
    if (WakeTime < 1./30.) return;
    WakeTime = FMath::Fmod(WakeTime,1./30.);
    if (!Wake)
        Wake = UKismetRenderingLibrary::CreateRenderTarget2D(this,1024,1024,RTF_RGBA8,FLinearColor::Transparent);
    if (!Wake) return;

    if (V >= .07)
    {
        auto Sea = [this](FVector Q) { return Ocean->SurfaceZAt(Q * 100.) * .01; };
        FFerryBuoyancy::Get().Waterline(P,Rotation,Sea,Contact);
        if (WakeDistance >= .48 && !Contact.IsEmpty())
        {
            const FVector2D Bow = FVector2D(Rotation.GetForwardVector()).GetSafeNormal() * FMath::Sign(Speed);
            const FVector2D Right(-Bow.Y,Bow.X);
            const double Gain = FMath::Clamp(V/4.,.14,1.);
            for (double Side : {-1.,1.})
            {
                // Find the forward shoulder on each side, even when backing astern.
                double Best = -DBL_MAX;
                FVector2D Shoulder(0,0);
                for (const FVector& Q : Contact)
                {
                    const FVector2D R(Q-P);
                    const double Score = R.Dot(Bow)+2.4*Side*R.Dot(Right);
                    if (Score > Best) { Shoulder = FVector2D(Q); Best = Score; }
                }
                const int32 Count = FMath::Clamp(FMath::FloorToInt(WakeDistance/.48),1,8);
                for (int32 I=0; I<Count; ++I)
                {
                    const FVector2D Offset = -Bow * (.48 * I) + Right * Random.FRandRange(-.24f,.24f);
                    const FVector2D Wave = Right * (Side * V * .34);
                    Foam.Add({Shoulder+Offset,Wave,1.3,.48*Gain,10.});
                    Foam.Add({Shoulder+Offset,Wave*.69,1.25,.25*Gain,8.});
                    // Propeller wash spreads both toward the centreline and outward.
                    // Vary the mix, width and drift instead of leaving two straight stripes.
                    const FVector2D Prop = FVector2D(P) - Bow * (Speed > 0 ? 24.4 : 23.5) + Right * (Side*2.95);
                    const FVector2D Drift = -Bow*(1.3+V*.11) + Right * Random.FRandRange(-.95f,.95f);
                    Foam.Add({Prop+Offset,Drift+Wave*.11,Random.FRandRange(1.85f,2.85f),
                              Random.FRandRange(.18f,.41f)*Gain,14.});
                    Foam.Add({Prop+Offset,Drift-Wave*.49,1.65,Gain*.17,9.});
                }
            }
            WakeDistance = FMath::Fmod(WakeDistance,.48);
        }
    }
    else Contact.Reset();
    DrawWake(P,Rotation,Speed);
}

void UVehicleTrails::DrawWake(FVector P,FQuat Rotation,double Speed)
{
    constexpr double Span = 256.;
    const FVector2D Bow = FVector2D(Rotation.GetForwardVector()).GetSafeNormal();
    // A north-aligned, texel-snapped window follows the ship. Wake samples stay world-locked.
    const FVector2D Center(FMath::GridSnap(P.X,.25),FMath::GridSnap(P.Y,.25));
    UKismetRenderingLibrary::ClearRenderTarget2D(this,Wake,FLinearColor::Transparent);
    UCanvas* Canvas = nullptr;
    FVector2D Size;
    FDrawToRenderTargetContext Context;
    UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this,Wake,Canvas,Size,Context);
    if (!Canvas) return;
    FCanvasTriangleItem Batch(FVector2D::ZeroVector,FVector2D::ZeroVector,FVector2D::ZeroVector,GWhiteTexture);
    Batch.BlendMode = SE_BLEND_Translucent;
    Batch.TriangleList.Reset((Contact.Num()+Foam.Num())*8);
    auto Stamp = [&](FVector2D Point,double Radius,double Gain)
    {
        if (Gain < .003 || (Point-Center).SizeSquared() > FMath::Square(Span*.54)) return;
        const FVector2D Pixel = (Point-Center)*(Size.X/Span)+Size*.5;
        const double R = Radius * (Size.X/Span);
        constexpr double D = .70710678;
        static const FVector2D Ring[] = {{1,0},{D,D},{0,1},{-D,D},{-1,0},{-D,-D},{0,-1},{D,-D},{1,0}};
        for (int32 J=0; J<8; ++J)
        {
            auto& T = Batch.TriangleList.AddDefaulted_GetRef();
            T.V0_Pos = Pixel;
            T.V1_Pos = Pixel + R*Ring[J];
            T.V2_Pos = Pixel + R*Ring[J+1];
            T.V0_UV = T.V1_UV = T.V2_UV = FVector2D::ZeroVector;
            T.V0_Color = FLinearColor(1,1,1,Gain);
            T.V1_Color = T.V2_Color = FLinearColor(1,1,1,0);
        }
    };
    for (const FFoam& F : Foam)
    {
        const double T = F.Age/F.Life;
        Stamp(F.P,F.Radius*(1.+2.5*T),F.Gain*FMath::Square(1.-T)/(1.+3.*T));
    }
    const double Strength = FMath::Clamp(FMath::Abs(Speed)/3.,0.,1.);
    for (const FVector& Q : Contact)
    {
        const double Front = FMath::Clamp(FVector2D(Q-P).Dot(Bow)*FMath::Sign(Speed)/25.,0.,1.);
        Stamp(FVector2D(Q),.72+Strength*(.55+Front),Strength*(.47+.38*Front));
    }
    if (Batch.TriangleList.Num()) Canvas->DrawItem(Batch);
    UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this,Context);
    if (auto* MID = Ocean->GetWaterMaterialInstance())
    {
        BoundWater = MID;
        MID->SetTextureParameterValue(TEXT("HullWake"),Wake);
        MID->SetVectorParameterValue(TEXT("WakeRegion"),FLinearColor(Center.X*100.,Center.Y*100.,1./(Span*100.),0));
    }
}
