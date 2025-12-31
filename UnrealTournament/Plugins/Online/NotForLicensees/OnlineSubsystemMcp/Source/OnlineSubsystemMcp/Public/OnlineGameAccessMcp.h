#pragma once

#include "BaseServiceMcp.h"

class ONLINESUBSYSTEMMCP_API FOnlineGameAccessMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineGameAccessMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineGameAccessMcp() override {}

	void Tick(float DeltaTime) {}
};
