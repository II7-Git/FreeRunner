// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FreeRunner : ModuleRules
{
	public FreeRunner(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"UMG",
			"Slate",
			"SlateCore",
			"Niagara"
		});

		// 모듈 루트 기준 include (예: #include "Core/FRLogChannels.h")
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
