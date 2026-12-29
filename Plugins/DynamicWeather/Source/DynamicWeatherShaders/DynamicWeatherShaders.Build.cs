using UnrealBuildTool;
public class DynamicWeatherShaders : ModuleRules
{
    public DynamicWeatherShaders(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.Add("Core");
        PrivateDependencyModuleNames.AddRange(new[] { "Engine", "CoreUObject", "RenderCore", "RHI", "Projects" });
    }
}
