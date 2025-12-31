#pragma once

#include "CommerceServiceMcp.h"

class FOnlineCatalogServiceMcp : public FCommerceServiceMcp, public TSharedFromThis<FOnlineCatalogServiceMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineCatalogServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FCommerceServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineCatalogServiceMcp() override {}
};
