#pragma once

#include "BaseServiceMcp.h"

class ONLINESUBSYSTEMMCP_API FOnlineCodeRedemptionServiceMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineCodeRedemptionServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineCodeRedemptionServiceMcp() override {}
};
