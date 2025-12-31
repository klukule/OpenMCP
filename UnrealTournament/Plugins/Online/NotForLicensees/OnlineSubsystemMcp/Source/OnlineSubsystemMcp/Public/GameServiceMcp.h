#pragma once

#include "BaseServiceMcp.h"

/**
 * Base class for all services operating against the Game-specific Service
 */
class ONLINESUBSYSTEMMCP_API FGameServiceMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	* @param InIniSectionName ini section name to load configuration from
	* 
	*/
	FGameServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName);

	/**
	* Destructor
	*/
	virtual ~FGameServiceMcp() override {}

	//~ Begin FBaseServiceMcp interface
	virtual void UpdateServiceConfigFromDefaultIni() override;
	virtual FString GetBaseUrl() override;
	//~ End FBaseServiceMcp interface

	/**
	 * Get the game backend name (e.g. "Live")
	 */
	virtual FString GetGameBackendName() { return ConfigMcp.GameBackend; }

	/**
	 * Get the game name (e.g. "UnrealTournament")
	 */
	virtual FString GetGameName() { return ConfigMcp.GameName; }

	/**
	 * Whether the service is public facing or internal only
	 */
	virtual bool IsPublicFacing() { return ConfigMcp.bIsPublicFacing; }

	/**
	 * Whether to periodically check service availability against Lightswitch service
	 */
	virtual bool ShouldCheckServiceAvailability() { return ConfigMcp.bShouldCheckServiceAvailability; }

	/**
	 * Get the service availability ID for Lightswitch checks
	 */
	virtual FString GetGameServiceAvailabilityId() { return ConfigMcp.ServiceAvailabilityId; }

	/**
	 * Get the global chat channel name
	 */
	virtual FString GetGlobalChatChannel() { return ConfigMcp.GlobalChatChannel; }
};
