#pragma once

#include "BaseServiceMcp.h"

class ONLINESUBSYSTEMMCP_API FOnlineServiceAvailabilityMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineServiceAvailabilityMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineServiceAvailabilityMcp() override {}

	void Tick(float DeltaTime) {}
};
