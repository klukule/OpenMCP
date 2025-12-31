#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpModule.h"
#include "OnlineSubsystemMcpPrivate.h"

// FOnlineSubsystemMcpModule

IMPLEMENT_MODULE(FOnlineSubsystemMcpModule, OnlineSubsystemMcp);

/**
 * Class responsible for creating instance(s) of the subsystem
 */
class FOnlineFactoryMcp final : public IOnlineFactory
{
public:
	virtual IOnlineSubsystemPtr CreateSubsystem(FName InstanceName) override
	{
		if (FOnlineSubsystemMcp::IsEnabled())
		{
			FOnlineSubsystemMcpPtr OnlineSub = MakeShared<FOnlineSubsystemMcp, ESPMode::ThreadSafe>(InstanceName);

			if (!OnlineSub->Init())
			{
				UE_LOG_ONLINE(Warning, TEXT("MCP API failed to initialize %s!"), *InstanceName.ToString());
				OnlineSub->Shutdown();
				OnlineSub = nullptr;
			}

			return OnlineSub;
		}
		else
		{
			static bool bHasAlerted = false;
			if (!bHasAlerted)
			{
				UE_LOG_ONLINE(Log, TEXT("MCP API disabled!"));
				bHasAlerted = true;
			}

			return nullptr;
		}
	}
};

void FOnlineSubsystemMcpModule::StartupModule()
{
	UE_LOG_ONLINE(Log, TEXT("MCP Startup!"));

	McpFactory = new FOnlineFactoryMcp();

	// Create and register our singleton factory with the main online subsystem for easy access
	FOnlineSubsystemModule& OSS = FModuleManager::GetModuleChecked<FOnlineSubsystemModule>("OnlineSubsystem");
	OSS.RegisterPlatformService(MCP_SUBSYSTEM, McpFactory);
}

void FOnlineSubsystemMcpModule::ShutdownModule()
{
	UE_LOG_ONLINE(Log, TEXT("MCP Shutdown!"));

	FOnlineSubsystemModule& OSS = FModuleManager::GetModuleChecked<FOnlineSubsystemModule>("OnlineSubsystem");
	OSS.UnregisterPlatformService(MCP_SUBSYSTEM);

	delete McpFactory;
	McpFactory = nullptr;
}
