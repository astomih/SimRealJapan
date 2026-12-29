#include "DWNoise.h"
#include "Async/ParallelFor.h"

namespace DWAssets
{
static uint32 Scramble(uint32 I)
{
    I ^= I>>16;
    I *= 0x7feb352du;
    I ^= I>>15;
    I *= 0x846ca68bu;
    return I^(I>>16);
}

static uint32 Cell(int X,int Y,int Z,int N,uint32 Seed)
{
    const uint32 Mask = N-1;
    return Scramble(Seed ^ (X&Mask)*73856093u ^ (Y&Mask)*19349663u ^ (Z&Mask)*83492791u);
}

static float Worley(FVector3f P,int N,uint32 Seed)
{
    P *= float(N);
    const FIntVector C(FMath::FloorToInt(P.X),FMath::FloorToInt(P.Y),FMath::FloorToInt(P.Z));
    P -= FVector3f(C);
    float Best = 1.f;
    for (int K=-1; K<=1; ++K)
        for (int J=-1; J<=1; ++J)
            for (int I=-1; I<=1; ++I)
            {
                const uint32 V = Cell(C.X+I,C.Y+J,C.Z+K,N,Seed);
                const FVector3f Jitter(V&255,(V>>8)&255,(V>>16)&255);
                Best = FMath::Min(Best,(FVector3f(I,J,K)+Jitter/255.f-P).SizeSquared());
            }
    return 1.f-FMath::Sqrt(Best);
}

static float Perlin(FVector3f P,int N,uint32 Seed)
{
    P *= float(N);
    const FIntVector C(FMath::FloorToInt(P.X),FMath::FloorToInt(P.Y),FMath::FloorToInt(P.Z));
    P -= FVector3f(C);
    const auto Fade = [](float T){ return T*T*T*(T*(6*T-15)+10); };
    const FVector3f W(Fade(P.X),Fade(P.Y),Fade(P.Z));
    float Sum = 0.f;
    for (int I=0; I<8; ++I)
    {
        const int X=I&1,Y=(I>>1)&1,Z=(I>>2)&1;
        const uint32 G=Cell(C.X+X,C.Y+Y,C.Z+Z,N,Seed);
        const FVector3f D=P-FVector3f(X,Y,Z);
        const float A=D[(G>>4)%3], B=D[((G>>4)+1)%3];
        Sum += ((G&1 ? A : -A)+(G&2 ? B : -B))*(X ? W.X : 1-W.X)*(Y ? W.Y : 1-W.Y)*(Z ? W.Z : 1-W.Z);
    }
    return Sum;
}

static float FBM(FVector3f P,uint32 Seed)
{
    return .5f+.7f*Perlin(P,4,Seed)+.35f*Perlin(P,8,Seed)+.175f*Perlin(P,16,Seed)+.0875f*Perlin(P,32,Seed);
}

static FColor Pack(float R,float G,float B,float A=1.f)
{
    return FLinearColor(R,G,B,A).ToFColor(false);
}

void BuildFields(UWeatherFieldData& Out,uint32 Seed)
{
    // 分割をまたいでも結果が変わらないよう各格子点の座標から乱数を決める。
    auto Fill = [](TArray<FColor>& Array,int N,int Depth,auto Pixel)
    {
        Array.SetNumUninitialized(N*N*Depth);
        FColor* Dest = Array.GetData();
        ParallelFor(N*Depth,[=](int Row)
        {
            for (int X=0; X<N; ++X)
                Dest[Row*N+X] = Pixel((FVector3f(X,Row%N,Row/N)+FVector3f(.5f))/float(N));
        });
    };
    Fill(Out.BaseNoise,128,128,[=](FVector3f P)
    {
        const float W=Worley(P,4,Seed);
        return Pack(.7f*FBM(P,Seed)+.3f*W,Worley(P,8,Seed),Worley(P,16,Seed),W);
    });
    Fill(Out.DetailNoise,32,32,[=](FVector3f P)
    {
        return Pack(Worley(P,2,Seed),Worley(P,4,Seed),Worley(P,8,Seed));
    });
    Fill(Out.Curl,128,1,[=](FVector3f P)
    {
        const FVector3f X(1.f/128,0,0),Y(0,1.f/128,0);
        return Pack(.5f+3.f*(FBM(P+Y,Seed)-FBM(P-Y,Seed)),.5f-3.f*(FBM(P+X,Seed)-FBM(P-X,Seed)),0);
    });
    Fill(Out.Profiles,256,1,[](FVector3f P)
    {
        constexpr float Rise[]={.15f,.11f,.22f,.22f,.13f,.25f,.29f,.41f};
        constexpr float Fall[]={.41f,.79f,.67f,.53f,.77f,.46f,.68f,.55f};
        const int I=int(P.Y*8);
        const float Anvil = I==1 ? .78f+.22f*FMath::Cos(6.f*P.X) : 1.f;
        const float V=FMath::SmoothStep(0.f,Rise[I],P.X)*(1.f-FMath::SmoothStep(Fall[I],1.f,P.X))*Anvil;
        return Pack(V,V,V);
    });
    Fill(Out.Map,1024,1,[=](FVector3f P)
    {
        P.Z=.371f;
        const float Coverage=FBM(P,Seed);
        return Pack(Coverage,FBM(P,Seed+11),.66f*Coverage+.34f*FBM(P,Seed+99),FBM(P,Seed+157));
    });
}
}
