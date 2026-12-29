#include "WeatherComponents.h"
#include "SunPosition.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/World.h"

void UWeatherTimeComponent::Advance(double Seconds)
{
    if (Clock.bPaused) return;
    const int64 Change = FMath::RoundToInt64(FMath::Clamp(Seconds*Clock.TimeScale,-1.e10,1.e10)*ETimespan::TicksPerSecond);
    Clock.DateTimeUTC = FDateTime(FMath::Clamp<int64>(Clock.DateTimeUTC.GetTicks()+Change,
        FDateTime(2,1,1).GetTicks(),FDateTime(9998,12,30).GetTicks()));
}

void UWeatherTimeComponent::Calculate()
{
    const double Zone = FMath::Clamp(Location.TimeZoneOffsetHours,-12.f,14.f);
    const auto Local = Clock.DateTimeUTC + FTimespan::FromHours(Zone);
    FSunPositionData Data;
    USunPositionFunctionLibrary::GetSunPosition(FMath::Clamp(Location.Latitude,-89.99,89.99),Location.Longitude,Zone,false,
        Local.GetYear(),Local.GetMonth(),Local.GetDay(),Local.GetHour(),Local.GetMinute(),Local.GetSecond(),Data);
    // UE 5.5 の戻り値はライト回転用に180度加算済み。北は -Y、東は +X。
    SunElevation = Data.CorrectedElevation - 180.f;
    ToSun = FRotator(SunElevation,Data.Azimuth-90.,0).Vector();
    const double Days = Clock.DateTimeUTC.GetJulianDay()-2451550.26;
    LunarAngle = FMath::Fmod(Days/29.530588853,1.)*UE_TWO_PI;
    MoonIllumination = .5-.5*FMath::Cos(LunarAngle);
    const FVector Axis = FRotator(Location.Latitude,-90.,0.).Vector();
    ToMoon = FQuat(Axis,LunarAngle).RotateVector(ToSun);
    Sidereal = FMath::Fmod(Days*1.002737909+Location.Longitude/360.,1.)*UE_TWO_PI;
}

FVector UWeatherWindComponent::Sample(const FWeatherState& S,FVector P,double Seconds,int32 Seed) const
{
    const float Phase = FMath::Fmod(Seconds*.073,1024.)+(Seed%8191)*.173f;
    FVector V = S.WindVelocityMPS*(1.+ShearPerKm*FMath::Clamp(P.Z/DW::MPerKm,0.,14.));
    V += V.GetSafeNormal()*S.GustStrengthMPS*FMath::PerlinNoise1D(Phase);
    const FVector Q = P/170.+FVector(Phase,Phase*.63,Phase*.17);
    const auto Potential = [](FVector X)
    {
        return FVector(FMath::PerlinNoise3D(X),FMath::PerlinNoise3D(X+FVector(7,21,5)),FMath::PerlinNoise3D(X+FVector(13,43,19)));
    };
    constexpr double E = .05;
    const FVector Dx = Potential(Q+FVector(E,0,0))-Potential(Q-FVector(E,0,0));
    const FVector Dy = Potential(Q+FVector(0,E,0))-Potential(Q-FVector(0,E,0));
    const FVector Dz = Potential(Q+FVector(0,0,E))-Potential(Q-FVector(0,0,E));
    V += FVector(Dy.Z-Dz.Y,Dz.X-Dx.Z,Dx.Y-Dy.X)*S.Turbulence/(2.*E);
    V.Z += ThermalMPS*FMath::PerlinNoise2D(FVector2D(Q)*.16)*S.Turbulence;
    return V + LocalVelocityMPS*(1.-FMath::SmoothStep(0.,FMath::Max(1.f,LocalRadiusM)*1.,FVector::Distance(P,LocalCenterM)));
}

bool UWeatherPrecipitationComponent::Sheltered(FVector Point) const
{
    const auto* World = GetWorld();
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(DWShelter),false,GetOwner());
    return World && World->LineTraceTestByChannel(Point,Point+FVector(0,0,CheckHeightM*DW::CmPerM),ECC_Visibility,Params);
}

float UWeatherEnvironmentComponent::FogDensity(float VisibilityM)
{
    // SceneCore.cpp の密度換算と HeightFogCommon.ush の水平極限を合わせる。
    constexpr double Ln2 = .69314718056;
    return -FMath::Loge(.02)*1000./(DW::CmPerM*Ln2*Ln2*FMath::Max(10.f,VisibilityM));
}

void UWeatherEnvironmentComponent::ApplyFog(UExponentialHeightFogComponent* Fog,const FWeatherState& S,EWeatherQuality Q)
{
    const float RainMist = .00015f*S.RainRateMMPerHour;
    Fog->SetFogDensity(FogDensity(S.VisibilityM)+RainMist);
    Fog->SetFogHeightFalloff(.14f+S.RelativeHumidity*.16f);
    Fog->SetVolumetricFog(Q!=EWeatherQuality::Low);
    Fog->SetVolumetricFogDistance(FogRangeM*DW::CmPerM);
    Fog->SetVolumetricFogExtinctionScale(FogExtinctionScale);
    Fog->SetVolumetricFogScatteringDistribution(FogDistribution);
}

void UWeatherLightningComponent::Reset(int32 Seed)
{
    Random.Initialize(Seed);
    Hazard = 0;
    Threshold = -FMath::Loge(FMath::Max(.00001f,Random.FRand()));
    Age = 10.f;
}

bool UWeatherLightningComponent::Advance(double Seconds,float Rate)
{
    Age += Seconds;
    Hazard += Rate*Seconds/60.;
    if (Hazard < Threshold || Rate <= 0.f) return false;
    Hazard = 0.f;
    Threshold = -FMath::Loge(FMath::Max(.00001f,Random.FRand()));
    return true;
}

float UWeatherLightningComponent::Intensity() const
{
    if (Age < .08f) return 1.f;
    if (Age < .16f || Age>.7f) return 0.f;
    return .75f*FMath::Exp(-12.f*(Age-.16f));
}

float UWeatherAudioComponent::ThunderDelay(FVector Listener,FVector Strike,float Speed) const
{
    return DW::Meters(Listener-Strike).Size()/FMath::Max(1.f,Speed);
}

float UWeatherAudioComponent::Gain(float Rate,float Ref,bool Indoor) const
{
    return (Indoor ? IndoorsGain : 1.f)*(1.f-FMath::Exp(-Rate/FMath::Max(.001f,Ref)));
}
