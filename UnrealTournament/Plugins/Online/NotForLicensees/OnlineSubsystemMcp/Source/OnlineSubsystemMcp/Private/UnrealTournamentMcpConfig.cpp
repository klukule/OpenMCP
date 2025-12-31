#include "OnlineSubsystemMcpPCH.h"
#define EPIC_OFFICIAL_CONFIGURATION 0

static bool UsesAccountService(const FString& ConfigSection)
{
	return ConfigSection == TEXT("OnlineSubsystemMcp.OnlineIdentityMcp")
		|| ConfigSection == TEXT("OnlineSubsystemMcp.OnlineAccountMappingMcp")
		|| ConfigSection == TEXT("OnlineSubsystemMcp.OnlineUsersMcp");
}

static bool UsesFriendsService(const FString& ConfigSection)
{
	return ConfigSection == TEXT("OnlineSubsystemMcp.OnlineFriendsMcp");
}

static bool UsesPersonaService(const FString& ConfigSection)
{
	return ConfigSection == TEXT("OnlineSubsystemMcp.OnlinePersonaMcp");
}

static bool UsesEntitlementService(const FString& ConfigSection)
{
	return ConfigSection == TEXT("OnlineSubsystemMcp.OnlineEntitlementsMcp");
}

static bool UsesImageService(const FString& ConfigSection)
{
	return ConfigSection == TEXT("OnlineSubsystemMcp.OnlineImageServiceMcp");
}


/**
 * Unreal Tournament specific MCP service configuration
 */
class UTMcpServiceConfig
{
public:
	UTMcpServiceConfig()
	{
		const FString CurrentGameName = FApp::GetGameName();
		if (CurrentGameName == TEXT("UnrealTournament"))
		{
			FServiceConfigMcp::GetMcpConfigurationDelegate().BindStatic(&UTMcpServiceConfig::UpdateMcpConfig);
			FOnlineSubsystemMcp::GetXmppConfigurationDelegate().BindStatic(&UTMcpServiceConfig::UpdateXmppConfig);
		}
	}

	static void UpdateMcpConfig(const FString& ConfigSection, const FString& InConfigOverride, const FName& InstanceName, FServiceConfigMcp& OutConfigMcp)
	{
		GetUTMcpConfiguration(InConfigOverride, OutConfigMcp.GameBackend, OutConfigMcp.BackendEnvironment);
		OutConfigMcp.GameName = TEXT("UnrealTournament");
		OutConfigMcp.Protocol = TEXT("https");
		OutConfigMcp.AppName = FString::Printf(TEXT("%s%s"), *OutConfigMcp.GameName, *OutConfigMcp.GameBackend);
		OutConfigMcp.bIsPublicFacing = OutConfigMcp.GameBackend == TEXT("Live");

		const FString GameBackend = OutConfigMcp.GameBackend;
		const FString& BackendEnv = OutConfigMcp.BackendEnvironment;
		FString ServerLevel = OutConfigMcp.AppName;

		FString ServerID, ServerSecret;
		GConfig->GetString(TEXT("OnlineSubsystemMcp"), TEXT("ServerID"), ServerID, GEngineIni);
		GConfig->GetString(TEXT("OnlineSubsystemMcp"), TEXT("ServerSecret"), ServerSecret, GEngineIni);

		FServicePermissionsMcp ServerPerms(FServicePermissionsMcp::DefaultServer, ServerID, FString());
		FServicePermissionsMcp ClientPerms(FServicePermissionsMcp::DefaultClient, TEXT("1252412dc7704a9690f6ea4611bc81ee"), FString());

#if EPIC_OFFICIAL_CONFIGURATION
		if (BackendEnv == TEXT("GameDev") || BackendEnv == TEXT("CI"))
		{
			ClientPerms.Key = TEXT("9e6f857588a7447dad647b7fc1ca09f2");
			ServerPerms.Key = TEXT("78c1c1214d3543df9fb319f323a74b12");

			if (FParse::Value(FCommandLine::Get(), TEXT("-SLevel="), ServerLevel, /*bQuoted*/ true))
			{
				if (ServerLevel == TEXT("trusted"))
				{
					ServerPerms.Id = TEXT("ad8def9ae6b84360b6c9b358aba06262");
					ServerPerms.Key = TEXT("69e9040b8e1e41dab55146382d9c8253");
				}
				else if (ServerLevel == TEXT("epic"))
				{
					ServerPerms.Id = TEXT("e0aca23dfb7348d6bad648bbe175a6e6");
					ServerPerms.Key = TEXT("f7051f62f5c54c0387bc9112a5775573");
				}
			}
		}
		else if (BackendEnv == TEXT("Prod") || BackendEnv == TEXT("Stage"))
		{
			ClientPerms.Key = TEXT("2ca0c925b4674852bff92b26f8322434");
			ServerPerms.Key = ServerSecret;
		}

		OutConfigMcp.AddServicePermissions(ServerPerms);
		OutConfigMcp.AddServicePermissions(ClientPerms);

		const bool bIsGameDevEnv = OutConfigMcp.BackendEnvironment == TEXT("GameDev");

		if (UsesAccountService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("account");
			OutConfigMcp.Domain = bIsGameDevEnv
				                      ? TEXT("account-public-service-common-gamedev.ol.epicgames.net")
				                      : TEXT("account-public-service-prod03.ol.epicgames.com");
		}
		else if (UsesFriendsService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("friends");
			OutConfigMcp.Domain = bIsGameDevEnv
				                      ? TEXT("friends-public-service-gamedev.ol.epicgames.net")
				                      : TEXT("friends-public-service-prod06.ol.epicgames.com");
		}
		else if (UsesPersonaService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("persona");
			OutConfigMcp.Domain = bIsGameDevEnv
				                      ? TEXT("persona-public-service-gamedev.ol.epicgames.net")
				                      : TEXT("persona-public-service-prod06.ol.epicgames.com");
		}
		else if (UsesEntitlementService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("entitlement");
			OutConfigMcp.Domain = bIsGameDevEnv
				                      ? TEXT("entitlement-public-service-gamedev.ol.epicgames.net")
				                      : TEXT("entitlement-public-service-prod08.ol.epicgames.com");
		}
		else if (UsesImageService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("imageservice");
			OutConfigMcp.Protocol = TEXT("https");
			OutConfigMcp.Domain = bIsGameDevEnv
				                      ? TEXT("launcher-resources.s3.amazonaws.com")
				                      : TEXT("cdn1.unrealengine.com");
		}
		else
		{
			OutConfigMcp.ServiceName = TEXT("ut");

			if (OutConfigMcp.GameBackend == TEXT("localhost"))
			{
				OutConfigMcp.Protocol = TEXT("http");
				OutConfigMcp.Domain = TEXT("127.0.0.1:8080");
			}
			else if (OutConfigMcp.GameBackend == TEXT("CI"))
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-ci.ol.epicgames.net");
			}
			else if (OutConfigMcp.GameBackend == TEXT("MainTesting"))
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-maintesting-gamedev.ol.epicgames.net");
			}
			else if (OutConfigMcp.GameBackend == TEXT("UEReleaseTesting"))
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-uereleasetesting-gamedev.ol.epicgames.net");
			}
			else if (
				OutConfigMcp.GameBackend == TEXT("DevLatest") ||
				OutConfigMcp.GameBackend == TEXT("DevTesting") ||
				OutConfigMcp.GameBackend == TEXT("ReleaseTesting") ||
				OutConfigMcp.GameBackend == TEXT("LiveTesting") ||
				OutConfigMcp.GameBackend == TEXT("UEMainTesting") ||
				OutConfigMcp.GameBackend == TEXT("UEDevTesting")
			)
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-gamedev.ol.epicgames.net");
			}
			else if (OutConfigMcp.GameBackend == TEXT("Stage"))
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-stage.ol.epicgames.net");
			}
			else if (
				OutConfigMcp.GameBackend == TEXT("DevPlaytest") ||
				OutConfigMcp.GameBackend == TEXT("PublicTest")
			)
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-publictest-prod12.ol.epicgames.com");
			}
			else if (
				OutConfigMcp.GameBackend == TEXT("Live") ||
				OutConfigMcp.GameBackend == TEXT("Dev"))
			{
				OutConfigMcp.Domain = TEXT("ut-public-service-prod10.ol.epicgames.com");
			}
			else
			{
				UE_LOG(LogOnlineGame, Warning, TEXT("Encountered unknown backend name for configuring UT backend URL: %s"), *OutConfigMcp.GameBackend);
			}
		}
#endif

		ClientPerms.Key = TEXT("2ca0c925b4674852bff92b26f8322434");
		ServerPerms.Key = ServerSecret;
		
		OutConfigMcp.AddServicePermissions(ServerPerms);
		OutConfigMcp.AddServicePermissions(ClientPerms);
		
		OutConfigMcp.Protocol = TEXT("https");
		OutConfigMcp.Domain = "master-ut4.timiimit.com";

		if (UsesAccountService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("account");
		}
		else if (UsesFriendsService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("friends");
		}
		else if (UsesPersonaService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("persona");
		}
		else if (UsesEntitlementService(ConfigSection))
		{
			OutConfigMcp.ServiceName = TEXT("entitlement");
		}
		else if (UsesImageService(ConfigSection))
		{
			// Only used for hosting static images for social overlay so we're fine using the official CDN  (since all resources it asks for are hardcoded in the social plugin)
			OutConfigMcp.ServiceName = TEXT("imageservice");
			OutConfigMcp.Domain = TEXT("cdn1.unrealengine.com");
		}
		else
		{
			OutConfigMcp.ServiceName = TEXT("ut");
		}
	}

	static void UpdateXmppConfig(const FString& InConfigOverride, FXmppServer& OutXmppServer)
	{
#if EPIC_OFFICIAL_CONFIGURATION
		FString EpicBackendEnvironment = InConfigOverride.IsEmpty() ? TEXT("UnrealTournamentDevLatest") : InConfigOverride;

		OutXmppServer.bUseSSL = true;

		FString UTGameBackend;
		FString UTMcpEnvironment;
		GetUTMcpConfiguration(InConfigOverride, UTGameBackend, UTMcpEnvironment);

		if (UTMcpEnvironment == TEXT("Prod"))
		{
			OutXmppServer.ServerAddr = TEXT("xmpp-service-prod.ol.epicgames.com");
			OutXmppServer.Domain = TEXT("prod.ol.epicgames.com");
		}
		else
		{
			OutXmppServer.ServerAddr = TEXT("xmpp-service-gamedev.ol.epicgames.net");
			OutXmppServer.Domain = TEXT("gamedev.ol.epicgames.net");
		}
#else
		// My own XMPP server connected to master-ut4.timiimit.com auth server
		OutXmppServer.ServerPort = 5222;
		OutXmppServer.bUseSSL = true;
		OutXmppServer.ServerAddr = "xmpp.jech.me";
		OutXmppServer.Domain = "xmpp.jech.me";
#endif
	}

	static void GetUTMcpConfiguration(const FString& InConfigOverride, FString& OutGameBackend, FString& OutMcpEnvironment)
	{
		FString EffectiveConfig = InConfigOverride.IsEmpty() ? TEXT("UnrealTournamentDevLatest") : InConfigOverride;

		FString BackendName = EffectiveConfig;
		BackendName.RemoveFromStart(TEXT("UnrealTournament"));

		if (BackendName == TEXT("CI"))
		{
			OutGameBackend = TEXT("CI");
			OutMcpEnvironment = TEXT("CI");
		}
		else if (BackendName == TEXT("Localhost"))
		{
			OutGameBackend = TEXT("Localhost");
			OutMcpEnvironment = TEXT("GameDev");
		}
		else if (
			BackendName == TEXT("MainTesting") ||
			BackendName == TEXT("UEMainTesting") ||
			BackendName == TEXT("UEDevTesting") ||
			BackendName == TEXT("UEReleaseTesting") ||
			BackendName == TEXT("DevLatest") ||
			BackendName == TEXT("DevTesting") ||
			BackendName == TEXT("ReleaseTesting") ||
			BackendName == TEXT("LiveTesting")
		)
		{
			OutGameBackend = BackendName;
			OutMcpEnvironment = TEXT("GameDev");
		}
		else if (
			BackendName == TEXT("DevStage") ||
			BackendName == TEXT("ReleaseStage") ||
			BackendName == TEXT("LiveStage")
		)
		{
			OutGameBackend = BackendName;
			OutMcpEnvironment = TEXT("Stage");
		}
		else if (
			BackendName == TEXT("DevPlaytest") ||
			BackendName == TEXT("PublicTest") ||
			BackendName == TEXT("Dev") ||
			BackendName == TEXT("Live")
		)
		{
			OutGameBackend = BackendName;
			OutMcpEnvironment = TEXT("Prod");
		}
		else
		{
			UE_LOG(LogOnlineGame, Warning, TEXT("Encountered unknown app name for configuring MCP environment: %s"), *BackendName);
			OutGameBackend.Empty();
			OutMcpEnvironment.Empty();
		}

		static bool bDidLogConfigSelection = false;
		if (!bDidLogConfigSelection)
		{
			UE_LOG(LogOnlineGame, Display, TEXT("MCP CONFIG: Selected %s backend in %s environment, based on passed override \"%s\""), *OutGameBackend, *OutMcpEnvironment, *InConfigOverride);
			bDidLogConfigSelection = true;
		}
	}
};

UTMcpServiceConfig UTMcpConfig;
