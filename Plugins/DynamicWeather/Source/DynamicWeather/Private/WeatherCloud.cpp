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
        Field->Curl.Num()!=128*128 || Field->BaseNoise.Num()!=128*128*128 || Field->DetailNoise.Num()!=32*32*32 || S.CloudCoverage<=0) return 0.f;
    const auto& Data = *Field;
    const float H = (FVector(Point.X,Point.Y,Point.Z+DW::PlanetRadiusM).Size()-DW::PlanetRadiusM-S.CloudBaseHeightM)/S.CloudThicknessM;
    if (H<=0 || H>=1) return 0.f;
    const int Type = int(S.CloudType);
    const FShape& Shape = Shapes[Type];
    FVector P = Point-AdvectionM*(1.+Shear*H);
    const auto Weather = Grid(Data.Map,1024,(Point-AdvectionM)/FMath::Max(100.f,MapExtentM)+FVector(MapSeed));
    const float Height = H/(.74f+.26f*Weather.A);
    if (Height>=1) return 0.f;
    const float Profile = Grid(Data.Profiles,256,FVector(FMath::Clamp(Height,.002f,.998f),(Type+.5f+.75f*(Weather.G-.5f))/8.f,0)).R;
    const float Coverage = FMath::Clamp(S.CloudCoverage+(Weather.R-.5f)*.42f-.12f,0.f,1.f);
    P.X /= Shape.Stretch;
    P.Z -= Evolution;
    P /= Shape.Scale;
    const auto Curl = Grid(Data.Curl,128,P*2.);
    P += FVector(Curl.R-.5f,Curl.G-.5f,0)*.085;
    const auto Base = Grid(Data.BaseNoise,128,P,true);
    const auto Detail = Grid(Data.DetailNoise,32,P*6.+FVector(0,0,Evolution/1200.),true);
    const float ShapeNoise = .75f*Base.R+.15f*Base.G+.1f*Base.B;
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
    Volume->SetVisibility(S.CloudCoverage>0.f && S.CloudDensity>0.f);
    const float Extension = Quality>=EWeatherQuality::High ? S.CloudBaseHeightM*FMath::SmoothStep(0.f,.35f,S.RainRateMMPerHour) : 0.f;
    Volume->SetLayerBottomAltitude((S.CloudBaseHeightM-Extension)/DW::MPerKm);
    Volume->SetLayerHeight((S.CloudThicknessM+Extension)/DW::MPerKm);
    const FVector Slope=S.WindVelocityMPS/8.;
    Instance->SetVectorParameterValue(TEXT("Rain"),FLinearColor(Slope.X,Slope.Y,1-FMath::Exp(-.09f*S.RainRateMMPerHour),Extension));
    Instance->SetVectorParameterValue(TEXT("FlashRadius"),FLinearColor(FlashRadiusM,0,0,0));
    constexpr float Samples[] = {.35f,.65f,1.f,1.5f,2.5f};
    const float Count = Samples[int(Quality)];
    Volume->SetViewSampleCountScale(Count);
    Volume->SetShadowViewSampleCountScale(Count*.8f);
    Volume->SetReflectionViewSampleCountScale(Count*.5f);
    const FShape& Shape = Shapes[int(S.CloudType)];
    const FVector Origin = DW::Meters(GetOwner()->GetActorLocation());
    Instance->SetVectorParameterValue(TEXT("OriginM"),FLinearColor(Origin.X,Origin.Y,Origin.Z,MapSeed));
    Instance->SetVectorParameterValue(TEXT("Flow"),FLinearColor(AdvectionM.X,AdvectionM.Y,AdvectionM.Z,Evolution));
    Instance->SetVectorParameterValue(TEXT("Layer"),FLinearColor(S.CloudBaseHeightM,S.CloudThicknessM,S.CloudCoverage,S.CloudDensity));
    Instance->SetVectorParameterValue(TEXT("Type"),FLinearColor(float(S.CloudType),Shape.Scale,Shape.Stretch,Shape.Absorption));
    Instance->SetVectorParameterValue(TEXT("Noise"),FLinearColor(FMath::Max(100.f,MapExtentM),Shear,S.CloudErosion*Shape.Erosion,Quality!=EWeatherQuality::Low));
    Instance->SetVectorParameterValue(TEXT("Bolt"),FLinearColor(FlashPosition.X,FlashPosition.Y,FlashPosition.Z,Flash));
}
