#include "DynamicWeatherActor.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"

void UWeatherAudioComponent::Initialize()
{
    if (!GetWorld()->AllowAudioPlayback() || !Voices.IsEmpty()) return;
    for (const TCHAR* Kind : {TEXT("Rain"),TEXT("Wind"),TEXT("Hail"),TEXT("Thunder")})
    {
        auto* Voice=NewObject<UAudioComponent>(GetOwner());
        Voice->bAutoActivate=false;
        Voice->bAllowSpatialization=false;
        Voice->bIsUISound=false;
        Voice->SetSound(LoadObject<USoundWave>(nullptr,*(FString(TEXT("/DynamicWeather/Audio/SW_DW"))+Kind)));
        Voice->RegisterComponent();
        Voices.Add(Voice);
    }
}

void UWeatherAudioComponent::Mix(const FWeatherState& State,FVector Ear,float Delta)
{
    if (Voices.Num()!=4) return;
    for (int32 I=Pending.Num()-1; I>=0; --I)
    {
        if ((Pending[I]-=Delta)>0) continue;
        Voices.Last()->Play();
        Pending.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
    if ((MixIn-=Delta)>0) return;
    MixIn=.2f;
    auto* Weather=CastChecked<ADynamicWeatherActor>(GetOwner());
    const bool Indoor=Weather->IsLocationSheltered(Ear);
    const float Rate=Weather->Cloud->RainMask(Weather->LocalMeters(Ear))*State.RainRateMMPerHour;
    const float Levels[]={RainGain*Gain(Rate,6,Indoor),WindGain*Gain(Weather->GetWindVelocityAtLocation(Ear).Size(),9,Indoor),
        Hail*Gain(Rate,10,Indoor),ThunderGain*(Indoor ? .55f : 1.f)};
    for (int I=0; I<Voices.Num(); ++I)
    {
        auto* Voice=Voices[I].Get();
        Voice->SetLowPassFilterEnabled(Indoor);
        Voice->SetLowPassFilterFrequency(Indoor ? 950 : 19000);
        Voice->SetVolumeMultiplier(Levels[I]);
        if (I==3) continue;
        if (Levels[I]>.001f && !Voice->IsPlaying()) Voice->Play();
        else if (Levels[I]<=.001f && Voice->IsPlaying()) Voice->Stop();
    }
}
