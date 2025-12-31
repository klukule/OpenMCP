// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

namespace UnrealBuildTool.Rules
{
	public class UTMcpProfile : ModuleRules
	{
		public UTMcpProfile(TargetInfo Target)
		{
			PrivateDependencyModuleNames.AddRange(
				new string[]
				{
					"Core",
					"CoreUObject",
					"Engine",
					"OnlineSubsystem",
					"OnlineSubsystemUtils",
					"OnlineSubsystemMcp",
					"Json",
					"JsonUtilities",
					"HTTP",
				});

			PublicDependencyModuleNames.AddRange(
				new string[]
				{
					"McpProfileSys",
				});
		}
	}
}