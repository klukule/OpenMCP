// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Social : ModuleRules
{
	public Social(TargetInfo Target)
	{
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"InputCore",
				"Slate",
				"OnlineSubsystem",
				"Json",
				"ImageDownload"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"SlateCore",
				"Sockets",
				"OnlineSubsystem",
				"OnlineSubsystemMcp",
			}
		);

		PrivateIncludePaths.AddRange(
			new string[]
			{
				"Private",
				"Private/UI/Widgets",
				"Private/Models",
				"Private/Core",
				"Private/Layers/DataAccess",
				"Private/Layers/DataAccess/Analytics",
				"Private/Layers/Domain",
				"Private/Layers/Presentation",
				"Private/Layers/UI",
			}
		);

		PublicIncludePaths.AddRange(
			new string[]
			{
				"Public/Models",
				"Public/Interfaces",
				"Public/Layers/DataAccess",
				"Public/Layers/Domain",
				"Public/Layers/Presentation",
// 				"Public/Layers/UI"
			}
		);

		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
				"HTTP",
				"Analytics",
				"AnalyticsET",
			}
		);

		PrivateIncludePathModuleNames.AddRange(
			new string[]
			{
				"HTTP",
				"Analytics",
				"AnalyticsET",
			}
		);
	}
}