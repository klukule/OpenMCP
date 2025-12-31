#pragma once

#include "BaseServiceMcp.h"

/**
 * Base class for all services operating against the Account Service
 */
class ONLINESUBSYSTEMMCP_API FAccountServiceMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	* @param InIniSectionName ini section name to load configuration from
	* 
	*/
	FAccountServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName);

	/**
	* Destructor
	*/
	virtual ~FAccountServiceMcp() override {}

	//~ Begin FBaseServiceMcp interface
	virtual FString GetBaseUrl() override;
	virtual void UpdateServiceConfigFromDefaultIni() override;
	//~ End FBaseServiceMcp interface

protected:
	/**
	 * Get the destination redirect URL for authentication requests
	 */
	FString GetRedirectUrl() const;
};
