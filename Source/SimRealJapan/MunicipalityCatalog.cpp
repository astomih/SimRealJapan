#include "JapanNavigator.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
FString CompactName(FString Name)
{
    return Name.TrimStartAndEnd().Replace(TEXT(" "),TEXT("")).Replace(TEXT("　"),TEXT(""));
}
}

FString FJapanPlace::BuildingsUrl(int32 Level) const
{
    if (Level <= 0 || !LOD) return {};
    return FString::Printf(TEXT("https://api.plateauview.mlit.go.jp/datacatalog/3dtiles/%s-bldg-lod%d-texture-latest/tileset.json"),
        *LayerCode,Level);
}

const TArray<FJapanPlace>& UJapanNavigator::Places()
{
    static const TArray<FJapanPlace> Catalog = [] {
        TArray<FJapanPlace> Result;
        TArray<FString> Lines;
        if (!FFileHelper::LoadFileToStringArray(Lines,*(FPaths::ProjectContentDir()/TEXT("Locations/Japan.csv"))))
        {
            UE_LOG(LogTemp,Error,TEXT("Missing Content/Locations/Japan.csv"));
            return Result;
        }
        for (int32 I=1; I<Lines.Num(); ++I)
        {
            TArray<FString> Row;
            Lines[I].ParseIntoArray(Row,TEXT(","),false);
            if (Row.Num()!=7 || Row[0].Len()!=5 || Row[5].Len()!=5 || !Row[0].IsNumeric() || !Row[5].IsNumeric()) continue;
            FJapanPlace Place;
            Place.Code = Row[0];
            Place.Prefecture = Row[1];
            Place.Municipality = Row[2];
            Place.Latitude = FCString::Atod(*Row[3]);
            Place.Longitude = FCString::Atod(*Row[4]);
            Place.LayerCode = Row[5];
            Place.LOD = FCString::Atoi(*Row[6]);
            if (Place.Latitude >= 20. && Place.Latitude <= 46. && Place.Longitude >= 122. && Place.Longitude <= 154.)
                Result.Add(MoveTemp(Place));
        }
        return Result;
    }();
    return Catalog;
}

bool UJapanNavigator::FindMunicipality(const FString& Prefecture, const FString& Municipality, FJapanPlace& Result)
{
    const FString Pref = CompactName(Prefecture);
    const FString Name = CompactName(Municipality);
    Result = {};
    if (Pref.IsEmpty() || Name.IsEmpty()) return false;
    const FJapanPlace* Match = nullptr;
    int32 Candidates = 0;
    for (const auto& Place : Places())
    {
        if (Place.Prefecture != Pref && Place.Prefecture.LeftChop(1) != Pref) continue;
        if (Place.Municipality == Name || Place.Code == Name)
        {
            Result = Place;
            return true;
        }
        // A ward alone is enough only if unique within the prefecture.
        if ((Name.EndsWith(TEXT("区")) && Place.Municipality.EndsWith(TEXT("市")+Name)) ||
            Name.EndsWith(TEXT("郡")+Place.Municipality))
        {
            Match = &Place;
            ++Candidates;
        }
    }
    if (Candidates != 1) return false;
    Result = *Match;
    return true;
}

bool UJapanNavigator::GoToMunicipality(const FString& Prefecture, const FString& Municipality)
{
    FJapanPlace Place;
    if (!FindMunicipality(Prefecture,Municipality,Place))
    {
        Error = TEXT("該当する自治体を特定できません。市名と区名を指定してください。");
        return false;
    }
    return Navigate(Place);
}

void UJapanNavigator::Open()
{
    bOpen = true;
    bCities = false;
    Error.Reset();
    const auto& All = Places();
    if (!Prefectures.Num())
        for (const auto& Place : All) Prefectures.AddUnique(Place.Prefecture);
    PrefIndex = FMath::Max(0,Prefectures.IndexOfByKey(bExploring ? Current.Prefecture : FString(TEXT("東京都"))));
    if (bExploring && !Current.LOD) bFilter = false;
    RebuildRows();
    const FString Code = bExploring ? Current.Code : TEXT("13101");
    const int32 Active = CityRows.IndexOfByPredicate([&](int32 I){ return All[I].Code == Code; });
    if (Active != INDEX_NONE) CityIndex = Active;
}

void UJapanNavigator::RebuildRows()
{
    CityIndex = 0;
    CityRows.Reset();
    const auto& All = Places();
    if (!Prefectures.IsValidIndex(PrefIndex)) return;
    for (int32 I=0; I<All.Num(); ++I)
        if (All[I].Prefecture == Prefectures[PrefIndex] && (!bFilter || All[I].LOD))
            CityRows.Add(I);
}

const FJapanPlace* UJapanNavigator::Highlighted() const
{
    return CityRows.IsValidIndex(CityIndex) ? &Places()[CityRows[CityIndex]] : nullptr;
}

void UJapanNavigator::ToggleFilter()
{
    if (UsesIonBuildings()) return;
    bFilter = !bFilter;
    RebuildRows();
    if (CityRows.IsEmpty()) bCities = false;
}

void UJapanNavigator::ChangeColumn()
{
    bCities = !bCities && !CityRows.IsEmpty();
}

void UJapanNavigator::Move(int32 Direction)
{
    Error.Reset();
    int32& Cursor = bCities ? CityIndex : PrefIndex;
    const int32 Count = bCities ? CityRows.Num() : Prefectures.Num();
    if (!Count) return;
    Cursor = (Cursor + Direction%Count + Count)%Count;
    if (!bCities) RebuildRows();
}
