#include "WeatherComponents.h"
#include "Components/VolumetricCloudComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
FLinearColor Texel(const TArray<FColor>& Pixels,int32 N,int32 X,int32 Y,int32 Z=0)
{
    const FColor C = Pixels[(X&(N-1))+N*((Y&(N-1))+N*(Z&(N-1)))];
    return C.ReinterpretAsLinear();
}

FLinearColor Grid(const TArray<FColor>& Pixels,int32 N,FVector Point,bool Volume=false)
{
    Point = Point*N-FVector(.5);
    const int32 I = FMath::FloorToInt(Point.X), J = FMath::FloorToInt(Point.Y), K = FMath::FloorToInt(Point.Z);
    auto Slice = [&](int32 Z)
    {
        return FMath::Lerp(
            FMath::Lerp(Texel(Pixels,N,I,J,Z),Texel(Pixels,N,I+1,J,Z),float(Point.X-I)),
            FMath::Lerp(Texel(Pixels,N,I,J+1,Z),Texel(Pixels,N,I+1,J+1,Z),float(Point.X-I)),float(Point.Y-J));
    };
    return Volume ? FMath::Lerp(Slice(K),Slice(K+1),float(Point.Z-K)) : Slice(0);
}
struct FShape { float Scale, Stretch, Absorption, Erosion; };
constexpr FShape Shapes[] = {
    {10500,1,1,1},{19000,1,1.45f,.64f},{22000,1.25f,.68f,.25f},{12500,1.35f,.92f,.8f},
    {19000,1.45f,1.38f,.4f},{6200,1.2f,.8f,1},{16500,1.4f,.63f,.4f},{9000,4,.38f,1.2f}
};
static_assert(UE_ARRAY_COUNT(Shapes)==int(EWeatherCloudType::Cirrus)+1);

FShape MixedShape(const UWeatherCloudComponent& Cloud)
{
    FShape Blend{};
    for (int I=0; I<UE_ARRAY_COUNT(Shapes); ++I)
    {
        const float Weight=Cloud.GetTypeWeight(I);
        Blend.Scale+=Weight*Shapes[I].Scale;
        Blend.Stretch+=Weight*Shapes[I].Stretch;
        Blend.Absorption+=Weight*Shapes[I].Absorption;
        Blend.Erosion+=Weight*Shapes[I].Erosion;
    }
    return Blend;
}
}

void UWeatherCloudComponent::BeginTypeBlend()
{
    FMemory::Memcpy(StartWeights,TypeWeights,sizeof(TypeWeights));
}

void UWeatherCloudComponent::BlendType(EWeatherCloudType Target,float Alpha)
{
    const int Type=FMath::Clamp(int(Target),0,7);
    for (int I=0; I<UE_ARRAY_COUNT(TypeWeights); ++I)
        TypeWeights[I]=FMath::Lerp(StartWeights[I],I==Type ? 1.f : 0.f,Alpha);
}

float UWeatherCloudComponent::UpperBottom(const FWeatherState& State) const
{
    return FMath::Max(UpperBaseM,State.CloudBaseHeightM+State.CloudThicknessM+300.f);
}

void UWeatherCloudComponent::Advance(const FVector& Wind,double Seconds)
{
    AdvectionM += Wind*Seconds;
    Evolution += Seconds*UpdraftMPS;
}

float UWeatherCloudComponent::RainMask(FVector Point) const
{
    if (!Field || Field->Map.Num()!=1024*1024) return 1.f;
    const auto Map = Grid(Field->Map,1024,(Point-AdvectionM)/FMath::Max(100.f,MapExtentM)+FVector(MapSeed));
    return FMath::SmoothStep(.12f,.53f,Map.B);
}

float UWeatherCloudComponent::Density(const FWeatherState& S,FVector Point) const
{
    if (!Field || Field->Map.Num()!=1024*1024 || Field->Profiles.Num()!=256*256 ||
        Field->Curl.Num()!=128*128 || Field->BaseNoise.Num()!=128*128*128 || Field->DetailNoise.Num()!=32*32*32) return 0.f;
    const auto& Data = *Field;
    const float Altitude=(Point+FVector(0,0,DW::PlanetRadiusM)).Size()-DW::PlanetRadiusM;
    if (UpperCoverage>0.f && Altitude>=UpperBottom(S))
    {
        const float Z=(Altitude-UpperBottom(S))/FMath::Max(200.f,UpperThicknessM);
        if (Z>=1.f) return 0.f;
        const FVector Location=Point-UpperAdvectionM;
        FVector P(Location.X/52000.+Z*.065,Location.Y/9800.,Location.Z/7500.);
        P.Y+=(Grid(Data.Curl,128,P*.7).G-.5f)*.12f;
        const float Cover=Grid(Data.Map,1024,Location/FMath::Max(100.f,MapExtentM)+FVector(MapSeed+.37)).R;
        const float Shape=Grid(Data.BaseNoise,128,P,true).R;
        const float Filament=Grid(Data.DetailNoise,32,P*5.,true).G;
        const float D=FMath::Clamp((.8f*Shape+.2f*Filament+UpperCoverage+(Cover-.5f)*.4f-1.f)*2.f,0.f,1.f);
        return D*4.f*Z*(1.f-Z)*.32f;
    }
    const float H=(Altitude-S.CloudBaseHeightM)/S.CloudThicknessM;
    if (H<=0 || H>=1 || S.CloudCoverage<=0) return 0.f;
    const FShape Shape = MixedShape(*this);
    FVector P = Point-AdvectionM*(1.+Shear*H);
    const auto Weather = Grid(Data.Map,1024,(Point-AdvectionM)/FMath::Max(100.f,MapExtentM)+FVector(MapSeed));
    const float Height = H/(.74f+.26f*Weather.A);
    if (Height>=1) return 0.f;
    float Profile=0.f;
    for (int I=0; I<UE_ARRAY_COUNT(TypeWeights); ++I)
    {
        if (TypeWeights[I]<=0.f) continue;
        const FVector UV(FMath::Clamp(Height,.002f,.998f),(I+.5f+.75f*(Weather.G-.5f))/8.f,0);
        Profile+=TypeWeights[I]*Grid(Data.Profiles,256,UV).R;
    }
    const float Coverage = FMath::Clamp(S.CloudCoverage+(Weather.R-.5f)*.42f-.12f,0.f,1.f);
    P.X /= Shape.Stretch;
    P.Z -= Evolution;
    P /= Shape.Scale;
    // 広域の変形と回転した第2オクターブで水平の反復を抑える。
    const auto Region=Grid(Data.BaseNoise,128,P*.317,true);
    P+=FVector(Region.R-.5f,Region.G-.5f,0)*.21;
    const auto Curl = Grid(Data.Curl,128,P*2.);
    P += FVector(Curl.R-.5f,Curl.G-.5f,0)*.085;
    const auto Base = Grid(Data.BaseNoise,128,P,true);
    const auto Detail = Grid(Data.DetailNoise,32,P*6.+FVector(0,0,Evolution/1200.),true);
    const FVector Q(1.41*P.X-1.13*P.Y,1.13*P.X+1.41*P.Y,1.81*P.Z);
    const auto Octave=Grid(Data.BaseNoise,128,Q,true);
    const float ShapeNoise=.57f*Base.R+.13f*Base.G+.08f*Base.B+.22f*Octave.R+.12f*(Region.R-.5f);
    const float Edge = (.55f*Detail.R+.3f*Detail.G+.15f*Detail.B)*S.CloudErosion*Shape.Erosion;
    return FMath::Clamp((ShapeNoise+Coverage-1.f-(1.f-Profile)*.36f)*2.45f*Profile-Edge*.48f,0.f,1.f)*S.CloudDensity;
}

void UWeatherCloudComponent::Apply(UVolumetricCloudComponent* Volume,const FWeatherState& S,EWeatherQuality Quality)
{
    if (!CloudMaterial) { Volume->SetVisibility(false); return; }
    if (!Instance || Instance->Parent!=CloudMaterial)
    {
        Instance = UMaterialInstanceDynamic::Create(CloudMaterial,this);
        Volume->SetMaterial(Instance);
    }
    const bool Upper=UpperCoverage>0.f;
    Volume->SetVisibility(Upper || (S.CloudCoverage>0.f && S.CloudDensity>0.f));
    const float Extension = Quality>=EWeatherQuality::High ? S.CloudBaseHeightM*FMath::SmoothStep(0.f,.35f,S.RainRateMMPerHour) : 0.f;
    Volume->SetLayerBottomAltitude((S.CloudBaseHeightM-Extension)/DW::MPerKm);
    const float UpperDepth=FMath::Max(200.f,UpperThicknessM);
    const float Bottom=(S.CloudBaseHeightM-Extension);
    const float Span=Upper ? UpperBottom(S)+UpperDepth-Bottom : S.CloudThicknessM+Extension;
    Volume->SetLayerHeight(Span/DW::MPerKm);
    Instance->SetVectorParameterValue(TEXT("UpperLayer"),FLinearColor(Span,UpperBottom(S)-S.CloudBaseHeightM,UpperDepth,UpperCoverage));
    const float MapMip=FMath::Max(0,int(EWeatherQuality::High)-int(Quality));
    Instance->SetVectorParameterValue(TEXT("UpperFlow"),FLinearColor(UpperAdvectionM.X,UpperAdvectionM.Y,UpperAdvectionM.Z,MapMip));
    Instance->SetVectorParameterValue(TEXT("MixA"),FLinearColor(TypeWeights[0],TypeWeights[1],TypeWeights[2],TypeWeights[3]));
    Instance->SetVectorParameterValue(TEXT("MixB"),FLinearColor(TypeWeights[4],TypeWeights[5],TypeWeights[6],TypeWeights[7]));
    const FVector Slope=S.WindVelocityMPS/8.;
    Instance->SetVectorParameterValue(TEXT("Rain"),FLinearColor(Slope.X,Slope.Y,1-FMath::Exp(-.09f*S.RainRateMMPerHour),Extension));
    Instance->SetVectorParameterValue(TEXT("FlashRadius"),FLinearColor(FlashRadiusM,0,0,0));
    constexpr float Samples[] = {.35f,.75f,1.4f,2.f,3.f};
    const float Count = Samples[int(Quality)]*(Upper ? 1.5f : 1.f);
    Volume->SetViewSampleCountScale(Count);
    Volume->SetShadowViewSampleCountScale(Count*.8f);
    Volume->SetReflectionViewSampleCountScale(Count*.5f);
    const FShape Shape = MixedShape(*this);
    const FVector Origin = DW::Meters(GetOwner()->GetActorLocation());
    Instance->SetVectorParameterValue(TEXT("OriginM"),FLinearColor(Origin.X,Origin.Y,Origin.Z,MapSeed));
    Instance->SetVectorParameterValue(TEXT("Flow"),FLinearColor(AdvectionM.X,AdvectionM.Y,AdvectionM.Z,Evolution));
    Instance->SetVectorParameterValue(TEXT("Layer"),FLinearColor(S.CloudBaseHeightM,S.CloudThicknessM,S.CloudCoverage,S.CloudDensity));
    Instance->SetVectorParameterValue(TEXT("Type"),FLinearColor(float(S.CloudType),Shape.Scale,Shape.Stretch,Shape.Absorption));
    Instance->SetVectorParameterValue(TEXT("Noise"),FLinearColor(FMath::Max(100.f,MapExtentM),Shear,S.CloudErosion*Shape.Erosion,Quality!=EWeatherQuality::Low));
    Instance->SetVectorParameterValue(TEXT("Bolt"),FLinearColor(FlashPosition.X,FlashPosition.Y,FlashPosition.Z,Flash));
}
