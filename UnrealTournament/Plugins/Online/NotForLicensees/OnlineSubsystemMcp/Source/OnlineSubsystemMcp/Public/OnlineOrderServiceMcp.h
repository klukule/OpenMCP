#pragma once

#include "CommerceServiceMcp.h"

class ONLINESUBSYSTEMMCP_API FOnlineOrderServiceMcp : public FCommerceServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineOrderServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FCommerceServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineOrderServiceMcp() override {}
};
