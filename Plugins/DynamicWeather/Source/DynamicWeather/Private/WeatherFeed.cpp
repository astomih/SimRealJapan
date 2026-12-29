#include "WeatherFeed.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Interfaces/IHttpRequest.h"
#include "Misc/FileHelper.h"
#include "JsonObjectConverter.h"

void AWeatherFeed::SubmitWeather(FWeatherState Value)
{
    Value.Normalize();
    Latest=Value;
    bPending=true;
    LastError.Reset();
}

bool AWeatherFeed::SubmitJson(const FString& Json)
{
    FWeatherState Value=Baseline;
    TSharedPtr<FJsonObject> Object;
    auto Reader=TJsonReaderFactory<>::Create(Json);
    if (FJsonSerializer::Deserialize(Reader,Object) && Object.IsValid())
    {
        for (const auto& Pair:Object->Values)
        {
            if (!FWeatherState::StaticStruct()->FindPropertyByName(FName(*Pair.Key))) continue;
            if (!FJsonObjectConverter::JsonObjectToUStruct(Object.ToSharedRef(),&Value,0,0)) break;
            SubmitWeather(Value);
            return true;
        }
    }
    LastError=TEXT("Invalid weather JSON");
    return false;
}

void AWeatherFeed::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Request)
    {
        Request->OnProcessRequestComplete().Unbind();
        Request->CancelRequest();
        Request.Reset();
    }
    Super::EndPlay(Reason);
}

void AWeatherFeed::Fetch(FWeatherLocation Location)
{
    if (Request || FileOrURL.IsEmpty() || !HasActorBegunPlay()) return;
    FString URL=FileOrURL.Replace(TEXT("{lat}"),*FString::SanitizeFloat(Location.Latitude))
                        .Replace(TEXT("{lon}"),*FString::SanitizeFloat(Location.Longitude));
    Request=FHttpModule::Get().CreateRequest();
    Request->SetVerb(TEXT("GET"));
    Request->SetURL(URL);
    Request->SetTimeout(15.f);
    Request->OnProcessRequestComplete().BindWeakLambda(this,[this,Endpoint=FileOrURL](FHttpRequestPtr Req,FHttpResponsePtr Response,bool Ok)
    {
        Request.Reset();
        if (Input!=EWeatherInput::Http || Endpoint!=FileOrURL) return;
        if (Ok && Response && EHttpResponseCodes::IsOk(Response->GetResponseCode()))
            SubmitJson(Response->GetContentAsString());
        else LastError=TEXT("Weather request failed");
    });
    if (!Request->ProcessRequest())
    {
        LastError=TEXT("Cannot start weather request");
        Request.Reset();
    }
}

bool AWeatherFeed::SampleWeather_Implementation(FDateTime UTC,FWeatherLocation Location,FWeatherState& State,EWeatherSource& Source)
{
    State=Baseline;
    Source=EWeatherSource::Fixed;
    switch (Input)
    {
        case EWeatherInput::Fixed: break;
        case EWeatherInput::Preset:
            if (!Preset) return false;
            State=Preset->State;
            Source=EWeatherSource::Preset;
            break;
        case EWeatherInput::Procedural:
        {
            Source=EWeatherSource::Procedural;
            const double Hours=(UTC-FDateTime(2020,1,1)).GetTotalHours();
            const float V=FMath::PerlinNoise3D(FVector(Location.Latitude,Location.Longitude,Hours/4.+Seed*.71));
            State.CloudCoverage+=V;
            State.WindVelocityMPS*=1.+V;
            State.RainRateMMPerHour+=FMath::Max(0.f,V-.17f)*45;
            State.VisibilityM*=FMath::Clamp(1.f-2*V,.04f,1.f);
            break;
        }
        case EWeatherInput::JsonFile:
        {
            FString Text;
            if (!FFileHelper::LoadFileToString(Text,*FileOrURL)) { LastError=TEXT("Weather file unavailable"); return false; }
            if (!SubmitJson(Text)) return false;
            break;
        }
        case EWeatherInput::Http: Fetch(Location); break;
        case EWeatherInput::Simulator: break;
    }
    if (Input==EWeatherInput::Http || Input==EWeatherInput::JsonFile || Input==EWeatherInput::Simulator)
    {
        if (!bPending) return false;
        bPending=false;
        State=Latest;
        Source=Input==EWeatherInput::Simulator ? EWeatherSource::Simulator : Origin;
    }
    State.Normalize();
    return true;
}
