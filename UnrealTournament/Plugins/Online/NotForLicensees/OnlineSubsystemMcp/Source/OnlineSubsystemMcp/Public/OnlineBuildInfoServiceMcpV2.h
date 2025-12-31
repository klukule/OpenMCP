#pragma once

#include "CommerceServiceMcp.h"

class FOnlineBuildInfoServiceMcpV2 : public FCommerceServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineBuildInfoServiceMcpV2(FOnlineSubsystemMcp* InSubsystem) : FCommerceServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineBuildInfoServiceMcpV2() override {}
};
