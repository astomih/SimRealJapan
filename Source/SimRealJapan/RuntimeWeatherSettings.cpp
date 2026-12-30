#include "RuntimeWeatherSettings.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"

bool FRuntimeWeatherSettings::IsValid() const
{
    auto Within=[](double V,double Min,double Max){ return V>=Min && V<=Max; };
    const auto& M=Manual;
    return Version==1 && Within(RefreshSeconds,300,86400) && Within(BlendSeconds,0,600)
        && Within(LocalDate,19000101,21991231) && FDateTime::Validate(LocalDate/10000,LocalDate/100%100,LocalDate%100,0,0,0,0)
        && LocalHour>=0 && LocalHour<24 && Within(TimeScale,0,3600)
        && Quality<=EWeatherQuality::Cinematic && Within(UpperCoverage,0,1)
        && Within(WaveHeightM,0,30) && Within(PeakPeriodS,1,25) && Within(WaveFromDegrees,0,360)
        && M.CloudType<=EWeatherCloudType::Cirrus && Within(M.CloudCoverage,0,1) && Within(M.CloudDensity,0,1)
        && Within(M.CloudBaseHeightM,0,30000) && Within(M.CloudThicknessM,50,30000)
        && Within(M.CloudErosion,0,1) && Within(M.RainRateMMPerHour,0,500) && Within(M.SnowRateMMPerHour,0,500)
        && Within(M.TemperatureC,-100,80) && Within(M.RelativeHumidity,0,1) && Within(M.AtmosphericPressureHPa,100,1200)
        && Within(M.VisibilityM,10,500000) && Within(M.WindVelocityMPS.Size(),0,200)
        && Within(M.GustStrengthMPS,0,150) && Within(M.Turbulence,0,1)
        && Within(M.LightningRatePerMinute,0,120) && Within(M.AerosolDensity,0,1);
}

bool FRuntimeWeatherSettings::Save(const FString& Path) const
{
    FString Json;
    if (!IsValid() || !FJsonObjectConverter::UStructToJsonObjectString(*this,Json)) return false;
    auto& Files=IFileManager::Get();
    const FString Dir=FPaths::GetPath(Path);
    if (!Files.MakeDirectory(*Dir,true)) return false;
    const FString Temp=FPaths::CreateTempFilename(*Dir,TEXT("Weather"),TEXT(".tmp"));
    if (FFileHelper::SaveStringToFile(Json,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        && Files.Move(*Path,*Temp,true)) return true;
    Files.Delete(*Temp);
    return false;
}

bool FRuntimeWeatherSettings::Load(const FString& Path)
{
    FString Json;
    if (!FFileHelper::LoadFileToString(Json,*Path)) return false;
    TSharedPtr<FJsonObject> Data;
    if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Data) || !Data) return false;
    // ファイルの欠落や型の相違で、動作中の設定を部分的に書き換えない。
    FRuntimeWeatherSettings Candidate;
    if (!FJsonObjectConverter::JsonObjectToUStruct(Data.ToSharedRef(),&Candidate,0,0,true)
        || !Candidate.IsValid()) return false;
    *this=Candidate;
    return true;
}
