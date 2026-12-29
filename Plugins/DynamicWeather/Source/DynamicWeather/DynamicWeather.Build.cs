using UnrealBuildTool;

public class DynamicWeather : ModuleRules
{
    public DynamicWeather(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "DynamicWeatherShaders", "SunPosition", "Niagara", "Json", "JsonUtilities", "HTTP", "RenderCore", "RHI" });
    }
}
