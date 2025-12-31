#pragma once
#include "CommerceServiceMcp.h"

class FOnlinePaymentServiceMcp : public FCommerceServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePaymentServiceMcp(FOnlineSubsystemMcp* InSubsystem) : FCommerceServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlinePaymentServiceMcp() override {}
};
