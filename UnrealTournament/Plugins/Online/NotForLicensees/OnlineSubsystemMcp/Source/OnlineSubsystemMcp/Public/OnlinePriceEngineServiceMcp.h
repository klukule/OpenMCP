#pragma once

#include "CommerceServiceMcp.h"

class FOnlinePriceEngineServiceMcp : public FCommerceServiceMcp, public TSharedFromThis<FOnlinePriceEngineServiceMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePriceEngineServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FCommerceServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlinePriceEngineServiceMcp() override {}
};
