#include "WeatherModel.h"

void FWeatherState::Normalize()
{
    if (uint8(CloudType)>uint8(EWeatherCloudType::Cirrus)) CloudType=EWeatherCloudType::Cumulus;
    CloudCoverage = FMath::Clamp(CloudCoverage,0.f,1.f);
    CloudDensity = FMath::Clamp(CloudDensity,0.f,1.f);
    CloudErosion = FMath::Clamp(CloudErosion,0.f,1.f);
    Turbulence = FMath::Clamp(Turbulence,0.f,1.f);
    RelativeHumidity = FMath::Clamp(RelativeHumidity,0.f,1.f);
    AerosolDensity = FMath::Clamp(AerosolDensity,0.f,1.f);
    RainRateMMPerHour = FMath::Max(0.f,RainRateMMPerHour);
    SnowRateMMPerHour = FMath::Max(0.f,SnowRateMMPerHour);
    GustStrengthMPS = FMath::Max(0.f,GustStrengthMPS);
    LightningRatePerMinute = FMath::Max(0.f,LightningRatePerMinute);
    CloudBaseHeightM = FMath::Clamp(CloudBaseHeightM,0.f,30000.f);
    CloudThicknessM = FMath::Clamp(CloudThicknessM,50.f,30000.f);
    VisibilityM = FMath::Max(10.f,VisibilityM);
    AtmosphericPressureHPa = FMath::Max(1.f,AtmosphericPressureHPa);
    if (WindVelocityMPS.ContainsNaN()) WindVelocityMPS = FVector::ZeroVector;
}

float FWeatherState::DensityWeight(float Alpha,const FWeatherTransition* T)
{
    if (!T || Alpha<=0.f || Alpha>=1.f) return FMath::Clamp(Alpha,0.f,1.f);
    return T->Density ? FMath::Clamp(T->Density->GetFloatValue(Alpha),0.f,1.f) : FMath::SmoothStep(.18f,.76f,Alpha);
}

FWeatherState FWeatherState::Blend(const FWeatherState& A, const FWeatherState& B, float Alpha, const FWeatherTransition* T)
{
    if (Alpha <= 0.f) return A;
    if (Alpha >= 1.f) return B;
    auto Weight = [Alpha,T](UCurveFloat* Curve,float Start,float End)
    {
        if (!T) return Alpha;
        return Curve ? FMath::Clamp(Curve->GetFloatValue(Alpha),0.f,1.f) : FMath::SmoothStep(Start,End,Alpha);
    };
    const float Coverage = Weight(T ? T->Coverage.Get() : nullptr,0.f,.5f);
    const float Density = DensityWeight(Alpha,T);
    const float Wind = Weight(T ? T->Wind.Get() : nullptr,.1f,.65f);
    const float Rain = Weight(T ? T->Rain.Get() : nullptr,.55f,1.f);
    const float Snow = Weight(T ? T->Snow.Get() : nullptr,.48f,1.f);
    const float Fog = Weight(T ? T->Fog.Get() : nullptr,.35f,.87f);
    const float Lightning = Weight(T ? T->Lightning.Get() : nullptr,.5f,1.f);
    const float Temperature = Weight(T ? T->Temperature.Get() : nullptr,0.f,1.f);
    FWeatherState Out;
    Out.CloudType = Density < .5f ? A.CloudType : B.CloudType;
    Out.WindVelocityMPS = FMath::Lerp(A.WindVelocityMPS,B.WindVelocityMPS,Wind);
    Out.CloudCoverage = FMath::Lerp(A.CloudCoverage,B.CloudCoverage,Coverage);
    Out.CloudDensity = FMath::Lerp(A.CloudDensity,B.CloudDensity,Density);
    Out.CloudBaseHeightM = FMath::Lerp(A.CloudBaseHeightM,B.CloudBaseHeightM,Density);
    Out.CloudThicknessM = FMath::Lerp(A.CloudThicknessM,B.CloudThicknessM,Density);
    Out.CloudErosion = FMath::Lerp(A.CloudErosion,B.CloudErosion,Density);
    Out.RainRateMMPerHour = FMath::Lerp(A.RainRateMMPerHour,B.RainRateMMPerHour,Rain);
    Out.SnowRateMMPerHour = FMath::Lerp(A.SnowRateMMPerHour,B.SnowRateMMPerHour,Snow);
    Out.TemperatureC = FMath::Lerp(A.TemperatureC,B.TemperatureC,Temperature);
    Out.RelativeHumidity = FMath::Lerp(A.RelativeHumidity,B.RelativeHumidity,Fog);
    Out.AtmosphericPressureHPa = FMath::Lerp(A.AtmosphericPressureHPa,B.AtmosphericPressureHPa,Temperature);
    Out.VisibilityM = FMath::Lerp(A.VisibilityM,B.VisibilityM,Fog);
    Out.GustStrengthMPS = FMath::Lerp(A.GustStrengthMPS,B.GustStrengthMPS,Wind);
    Out.Turbulence = FMath::Lerp(A.Turbulence,B.Turbulence,Wind);
    Out.LightningRatePerMinute = FMath::Lerp(A.LightningRatePerMinute,B.LightningRatePerMinute,Lightning);
    Out.AerosolDensity = FMath::Lerp(A.AerosolDensity,B.AerosolDensity,Fog);
    return Out;
}

void FWeatherAccumulation::Integrate(const FWeatherState& State, double Seconds)
{
    // 雪は水当量に対する新雪の体積比を10と仮定。
    const float Hours = FMath::Max(0.,Seconds)/DW::SecondsPerHour;
    const float Melt = FMath::Min(SnowDepthM,FMath::Max(State.TemperatureC,0.f)*.001f*Hours);
    SnowDepthM += State.SnowRateMMPerHour*.01f*Hours - Melt;
    const float WaterMM = State.RainRateMMPerHour*Hours + Melt*100.f;
    const float Evaporation = (.08f+.06f*FMath::Max(0.f,State.TemperatureC)+.05f*State.WindVelocityMPS.Size())*(1.f-State.RelativeHumidity);
    const float FilmMM = Wetness*.25f+WaterMM-Evaporation*Hours;
    Wetness = FMath::Clamp(FilmMM/.25f,0.f,1.f);
    PuddleAmount = FMath::Clamp(PuddleAmount+(FMath::Max(0.f,FilmMM-.25f)-(.8f+Evaporation)*Hours)/6.f,0.f,1.f);
    IceAmount = FMath::Clamp(IceAmount+(State.TemperatureC<0 ? WaterMM*.15f+Wetness*Hours*.3f :
        -State.TemperatureC*.15f*Hours),0.f,1.f);
}
