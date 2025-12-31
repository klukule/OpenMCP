#pragma once

#include "BaseServiceMcp.h"

class ONLINESUBSYSTEMMCP_API FOnlineImageServiceMcp : public FBaseServiceMcp, public TSharedFromThis<FOnlineImageServiceMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineImageServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineImageServiceMcp")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineImageServiceMcp() override {}
};
