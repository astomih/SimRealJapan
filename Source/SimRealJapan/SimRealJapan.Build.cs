// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class SimRealJapan : ModuleRules
{
	public SimRealJapan(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "CesiumRuntime" });

		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json", "CustomWater", "SlateCore", "ProceduralMeshComponent", "RenderCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
