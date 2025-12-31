#pragma once

#include "BaseServiceMcp.h"

class FOnlineEulaServiceMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineEulaServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineEulaServiceMcp() override {}
};
