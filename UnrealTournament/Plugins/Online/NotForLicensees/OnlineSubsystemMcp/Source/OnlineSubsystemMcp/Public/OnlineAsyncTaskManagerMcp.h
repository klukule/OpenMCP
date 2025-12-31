#pragma once

#include "OnlineAsyncTaskManager.h"

class FOnlineSubsystemMcp;

/**
 *	MCP version of the async task manager to register the various MCP callbacks with the engine
 */
class FOnlineAsyncTaskManagerMcp : public FOnlineAsyncTaskManager
{
protected:
	/** Cached reference to the main online subsystem */
	FOnlineSubsystemMcp* Subsystem = nullptr;

public:
	/**
	* Constructor
	*
	* @param InOnlineSubsystem mcp subsystem being used
	*/
	FOnlineAsyncTaskManagerMcp(FOnlineSubsystemMcp* InOnlineSubsystem) : Subsystem(InOnlineSubsystem) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineAsyncTaskManagerMcp() override {}

	// FOnlineAsyncTaskManager
	virtual void OnlineTick() override;
};
