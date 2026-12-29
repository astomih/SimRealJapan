#include "DWGenerateCommandlet.h"
#include "DWBuilder.h"
#include "DWNoise.h"
#include "Engine/VolumeTexture.h"
#include "Engine/Texture2D.h"
#include "DynamicWeatherActor.h"

namespace DWAssets
{
bool BuildPrecipitation();
bool BuildTransientFX();
bool BuildOptics();
bool BuildSounds();
bool BuildRibbon();
bool BuildSample();
bool BuildSurface();
bool BuildCloud(UTexture* Base,UTexture* Detail,UTexture* Curl,UTexture* Profile,UTexture* Map);

static UTexture* MakeTexture(const FString& Leaf,int32 N,int32 Depth,const TArray<FColor>& Data)
{
    if (Exists(Leaf)) return LoadObject<UTexture>(nullptr,*Name(Leaf));
    UTexture* T = Depth==1 ? static_cast<UTexture*>(Create<UTexture2D>(Leaf)) : Create<UVolumeTexture>(Leaf);
    T->PreEditChange(nullptr);
    T->SRGB=false;
    T->CompressionSettings=TC_VectorDisplacementmap;
    T->MipGenSettings=TMGS_SimpleAverage;
    T->NeverStream = true;
    T->Source.Init(N,N,Depth,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Data.GetData()));
    T->PostEditChange();
    return Save(T) ? T : nullptr;
}

static bool Presets()
{
    struct FRow
    {
        const TCHAR* Id;
        int Type;
        float Cover, Density, Base, Depth, Rain, Snow, Temp, Wind, Visibility, Flash;
    };
    constexpr FRow Rows[]={
        {TEXT("Clear"),7,0,0,8000,600,0,0,23,2,80000,0},
        {TEXT("Sunny"),0,.32,.62,1700,1300,0,0,24,3,55000,0},
        {TEXT("PartlyCloudy"),0,.55,.82,1200,2700,0,0,21,5,45000,0},
        {TEXT("Cloudy"),3,.71,.8,1050,1900,0,0,20,6,30000,0},
        {TEXT("Overcast"),6,.99,.88,3000,1350,0,0,18,8,20000,0},
        {TEXT("Drizzle"),2,.82,.65,370,760,.9,0,17,3,7000,0},
        {TEXT("Rain"),4,.9,.76,680,1900,7,0,16,6,6000,0},
        {TEXT("HeavyRain"),4,.97,.97,460,3400,42,0,13,13,1800,0},
        {TEXT("Thunderstorm"),1,.91,1,600,8900,52,0,16,17,2100,10},
        {TEXT("Fog"),2,.51,.36,250,420,0,0,9,1,650,0},
        {TEXT("DenseFog"),2,.7,.5,180,680,0,0,7,1,110,0},
        {TEXT("Snow"),5,.8,.66,2100,1600,0,3,-3,4,4200,0},
        {TEXT("HeavySnow"),4,.94,.84,630,1900,0,12,-5,10,850,0},
        {TEXT("Blizzard"),3,.96,.88,400,2300,0,20,-11,26,250,0},
        {TEXT("Sandstorm"),2,.18,.38,1700,720,0,0,38,23,560,0}
    };
    for (const FRow& R : Rows)
    {
        const FString Leaf = FString(TEXT("Presets/WP_"))+R.Id;
        if (Exists(Leaf)) continue;
        auto* Preset = Create<UWeatherPreset>(Leaf);
        auto& S = Preset->State;
        S.CloudType = EWeatherCloudType(R.Type);
        S.CloudCoverage = R.Cover;
        S.CloudDensity = R.Density;
        S.CloudBaseHeightM = R.Base;
        S.CloudThicknessM = R.Depth;
        S.RainRateMMPerHour = R.Rain;
        S.SnowRateMMPerHour = R.Snow;
        S.TemperatureC = R.Temp;
        S.WindVelocityMPS = FVector(R.Wind,0,0);
        S.VisibilityM = R.Visibility;
        S.LightningRatePerMinute = R.Flash;
        S.AerosolDensity = R.Temp>35 ? 1.f : .1f;
        S.RelativeHumidity = R.Temp>35 ? .1f : R.Visibility<10000 ? .95f : .54f;
        if (!Save(Preset)) return false;
    }
    return true;
}

static bool Clouds(uint32 Seed)
{
    const FString Leaf=TEXT("VolumeTextures/DA_Field");
    UWeatherFieldData* Field = nullptr;
    if (Exists(Leaf)) Field = LoadObject<UWeatherFieldData>(nullptr,*Name(Leaf));
    else
    {
        Field = Create<UWeatherFieldData>(Leaf);
        BuildFields(*Field,Seed);
        if (!Save(Field)) return false;
    }
    if (!Field) return false;
    auto* Base = MakeTexture(TEXT("VolumeTextures/T_CloudBaseNoise"),128,128,Field->BaseNoise);
    auto* Detail = MakeTexture(TEXT("VolumeTextures/T_CloudDetailNoise"),32,32,Field->DetailNoise);
    auto* Curl = MakeTexture(TEXT("Textures/T_CloudCurlNoise"),128,1,Field->Curl);
    auto* Profiles = MakeTexture(TEXT("Textures/T_CloudHeightProfile"),256,1,Field->Profiles);
    auto* Map = MakeTexture(TEXT("Textures/T_WeatherMap"),1024,1,Field->Map);
    return Base && Detail && Curl && Profiles && Map && BuildCloud(Base,Detail,Curl,Profiles,Map);
}
}

UDWGenerateCommandlet::UDWGenerateCommandlet()
{
    IsEditor = true;
    IsClient = false;
    IsServer = false;
    LogToConsole = true;
}

int32 UDWGenerateCommandlet::Main(const FString& Params)
{
    uint32 Seed = 42;
    FParse::Value(*Params,TEXT("Seed="),Seed);
    return DWAssets::Presets() && DWAssets::Clouds(Seed) && DWAssets::BuildSurface() && DWAssets::BuildPrecipitation() && DWAssets::BuildTransientFX() && DWAssets::BuildOptics() && DWAssets::BuildSounds() && DWAssets::BuildRibbon() && DWAssets::BuildSample() ? 0 : 1;
}
