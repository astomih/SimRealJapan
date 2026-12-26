#include "WeatherData.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimWeatherDataTest, "SimRealJapan.Weather.Reports",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FSimWeatherDataTest::RunTest(const FString& Parameters)
{
    const FVector2D Origin(139.75, 35.68);
    const FDateTime Now = FDateTime::UtcNow();
    const auto Table = WeatherData::ParseObject(TEXT(R"({
        "1":{"lat":[35,41],"lon":[139,45]},
        "2":{"lat":[35,36],"lon":[139,45],"kjName":"B"},
        "3":{"lat":[35,30],"lon":[139,45],"kjName":"C"}
    })"));
    const auto Map = WeatherData::ParseObject(TEXT(R"({
        "1":{"temp":[2,1],"wind":[6,0],"windDirection":[4,0],"precipitation1h":[0,0]},
        "2":{"temp":[1,0],"wind":[7,0],"windDirection":[14,0],"precipitation10m":[0.5,0],"precipitation1h":[1,0]},
        "3":{"temp":[3,0],"wind":[2,0],"windDirection":[16,0],"precipitation1h":[0,0]}
    })"));
    const FLocalWeather Weather = WeatherData::NearestStation(Table, Map, Origin, Now);
    TestEqual(TEXT("Nearest complete station with good flags"), Weather.AmedasStation, FString(TEXT("B (2)")));
    TestEqual(TEXT("JMA wind bearing"), Weather.WindFromDegrees, 315.f);
    TestEqual(TEXT("10-minute rate"), Weather.PrecipitationMmPerHour, 3.f);
    TestFalse(TEXT("Distant station"), WeatherData::NearestStation(Table, Map, FVector2D(142, 43), Now).bValid);
    TestFalse(TEXT("Old report"), WeatherData::NearestStation(Table, Map, Origin, Now - FTimespan::FromHours(2)).bValid);

    const FString Time = FString::Printf(TEXT("%lld"), Now.ToUnixTimestamp());
    const FString Model = FString(TEXT(R"({"current":{"time":TIME,"temperature_2m":8.1,"cloud_cover":71,
        "precipitation":0.25,"interval":900,"weather_code":61,"is_day":1,"wind_speed_10m":2,"wind_direction_10m":45}})"))
        .Replace(TEXT("TIME"), *Time, ESearchCase::CaseSensitive);
    TestTrue(TEXT("Current weather fallback"), WeatherData::ParseForecast(Model).bValid);
    TestEqual(TEXT("Interval to hourly rate"), WeatherData::ParseForecast(Model).PrecipitationMmPerHour, 1.f);

    const FString Cell = FString(TEXT(R"({"latitude":35.6,"longitude":139.8,"current":{"time":TIME,
        "wave_height":0.3,"wave_peak_period":2.35,"wave_period":5.8,"wave_direction":336}})"))
        .Replace(TEXT("TIME"), *Time, ESearchCase::CaseSensitive);
    const FString Missing = Cell.Replace(TEXT(":2.35,"), TEXT(":null,"));
    const FString Farther = Cell.Replace(TEXT(":35.6,"), TEXT(":35.2,"));
    TestTrue(TEXT("Single sea cell"), WeatherData::ParseWaves(Cell, Origin).bValid);
    TestFalse(TEXT("Mean period cannot replace Tp"), WeatherData::ParseWaves(Missing, Origin).bValid);
    TestFalse(TEXT("Distant sea"), WeatherData::ParseWaves(Cell, FVector2D(142, 43)).bValid);
    const auto Best = WeatherData::ParseWaves(TEXT("[") + Farther + TEXT(",") + Missing + TEXT(",") + Cell + TEXT("]"), Origin);
    TestEqual(TEXT("Nearest valid sea"), Best.Latitude, 35.6);
    TestEqual(TEXT("Tp"), Best.TpSeconds, 2.35f);
    TestEqual(TEXT("From bearing"), Best.FromDegrees, 336.f);
    return true;
}
#endif
