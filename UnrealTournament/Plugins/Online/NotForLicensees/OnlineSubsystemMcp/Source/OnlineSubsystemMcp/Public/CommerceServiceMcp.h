#pragma once

#include "BaseServiceMcp.h"

/** 
 * unique identifier for items
 */
typedef FString FUniqueItemId;

/**
 * Base class for all services operating against the online commerce services
 */
class ONLINESUBSYSTEMMCP_API FCommerceServiceMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	* @param InIniSectionName ini section name to load configuration from
	* 
	*/
	FCommerceServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName);

	/**
	* Destructor
	*/
	virtual ~FCommerceServiceMcp() override {}

	//~ Begin FBaseServiceMcp interface
	virtual void UpdateServiceConfigFromDefaultIni() override;
	virtual FString GetBaseUrl() override;
	virtual TSharedRef<FOnlineHttpRequest> CreateOnlineHttpRequest() const override;
	//~ End FBaseServiceMcp interface

private:
	FString EnvironmentOverride;
};
