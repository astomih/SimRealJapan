#include "DWBuilder.h"
#include "Audio.h"
#include "Sound/SoundWave.h"

namespace DWAssets
{
bool BuildSounds()
{
    // 音声出力を無効化した Commandlet でも既定形式を解決する。
    FModuleManager::Get().LoadModule(TEXT("BinkAudioDecoder"));
    constexpr int32 Rate=24000;
    constexpr int32 Duration=8;
    FRandomStream Stream(810);
    int32 Index=0;
    for (const TCHAR* Type : {TEXT("Rain"),TEXT("Wind"),TEXT("Thunder"),TEXT("Hail")})
    {
        const int32 Kind=Index++;
        const FString Leaf=FString(TEXT("Audio/SW_DW"))+Type;
        if (Exists(Leaf)) continue;
        TArray<int16> Samples;
        Samples.SetNumUninitialized(Rate*Duration);
        float Bass=0,Body=0,Last=0,Tick=0;
        for (int32 I=0; I<Samples.Num(); ++I)
        {
            const float Seconds=float(I)/Rate;
            const float Noise=Stream.FRand()*2-1;
            Last=Body;
            Body+=.31f*(Noise-Body);
            Bass+=.031f*(Body-Bass);
            Tick=Stream.FRand()<(Kind==3 ? .002f : .012f) ? Stream.FRand() : .985f*Tick;
            float Amplitude=0;
            if (Kind==0) Amplitude=(Body-Last)*(.25f+.62f*Tick)+.24f*Body;
            if (Kind==1) Amplitude=Bass*(.64f+.23f*FMath::Sin(Seconds*UE_HALF_PI)+.1f*FMath::Sin(Seconds*UE_PI*3));
            if (Kind==2) Amplitude=(Bass*3.3f+Body*.16f+Noise*.31f*FMath::Exp(-Seconds*8))*
                (FMath::Exp(-Seconds*.71f)+.35f*FMath::Exp(-FMath::Abs(Seconds-1.45f)*2));
            if (Kind==3) Amplitude=Tick*(Body+.4f*Noise);
            Samples[I]=int16(32000*FMath::Clamp(Amplitude,-1.f,1.f)*FMath::Min(1.f,FMath::Min(I,Samples.Num()-I)/120.f));
        }
        TArray<uint8> Bytes;
        SerializeWaveFile(Bytes,reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16),1,Rate);
        auto* Wave=Create<USoundWave>(Leaf);
        Wave->NumChannels=1;
        Wave->Duration=Duration;
        Wave->SetSampleRate(Rate);
        Wave->bLooping=Kind!=2;
        Wave->RawData.UpdatePayload(FSharedBuffer::Clone(Bytes.GetData(),Bytes.Num()),Wave);
        Wave->InvalidateCompressedData();
        Wave->MarkPackageDirty();
        if (!Save(Wave)) return false;
    }
    return true;
}
}
