using UnrealBuildTool;

public class OnlineSubsystemMcp : ModuleRules
{
	public OnlineSubsystemMcp(TargetInfo Target)
	{
		Definitions.Add("ONLINESUBSYSTEMMCP_PACKAGE=1");

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Engine",
				"XMPP",
				"Core",
				"Sockets",
				"CoreUObject",
				"OnlineSubsystem",
				"OnlineSubsystemUtils",
				"Json",
				"JsonUtilities",
				"HTTP",
				"Stomp",
				"Analytics",
				"AnalyticsET"
			});

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
			}
		);
	}
}