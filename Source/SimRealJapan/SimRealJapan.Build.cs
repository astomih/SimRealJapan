// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SimRealJapan : ModuleRules
{
	public SimRealJapan(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "CesiumRuntime", "DynamicWeather" });

		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json", "JsonUtilities", "CustomWater", "SlateCore", "ProceduralMeshComponent", "RenderCore", "RHI" });
		
		// Windows SDK の min / max マクロと Cesium の numeric_limits の衝突を防ぐ。
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PrivateDefinitions.Add("NOMINMAX=1");
		}

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
