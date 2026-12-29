using UnrealBuildTool;

public class DynamicWeatherEditor : ModuleRules
{
    public DynamicWeatherEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] { "DynamicWeather", "UnrealEd", "AssetRegistry", "MaterialEditor", "Niagara", "NiagaraEditor", "Slate", "SlateCore", "LevelEditor", "ToolMenus", "Sequencer", "MovieScene", "NiagaraCore", "Projects", "GraphEditor", "PropertyEditor" });
    }
}
