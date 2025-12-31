#pragma once

#include "CoreMinimal.h"
#include "ModuleInterface.h"

/**
 * Online subsystem module class  (MCP Implementation)
 * Code related to the loading of the MCP module
 */
class FOnlineSubsystemMcpModule : public IModuleInterface
{
private:
	/** Class responsible for creating instance(s) of the subsystem */
	class FOnlineFactoryMcp* McpFactory = nullptr;

public:
	FOnlineSubsystemMcpModule() :
		McpFactory(nullptr) {}

	virtual ~FOnlineSubsystemMcpModule() {}

	// IModuleInterface

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	virtual bool SupportsDynamicReloading() override
	{
		return false;
	}

	virtual bool SupportsAutomaticShutdown() override
	{
		return false;
	}
};
