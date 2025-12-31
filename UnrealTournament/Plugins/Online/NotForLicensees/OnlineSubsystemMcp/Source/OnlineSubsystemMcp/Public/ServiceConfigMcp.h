#pragma once

#include "HttpRetrySystem.h"

struct ONLINESUBSYSTEMMCP_API FServicePermissionsMcp
{
	static const FString DefaultClient;
	static const FString DefaultServer;
	static const FString DefaultPurchaseClient;

	FServicePermissionsMcp(const FString& InName, const FString& InId, const FString& InKey);
	bool ParseConfig(const FString& ConfigStr);
	bool operator ==(const FServicePermissionsMcp& Other) const;

	FString Name;
	FString Id;
	FString Key;
};

class ONLINESUBSYSTEMMCP_API FServiceConfigMcp
{
public:
	FServiceConfigMcp();

	FUNC_DECLARE_DELEGATE(FMcpConfigOverrideDelegate, FString /*ReturnConfigSection*/)
	FUNC_DECLARE_DELEGATE(FMcpConfigurationDelegate, void, const FString& /*ConfigSection*/, const FString& /*ConfigOverride*/, const FName& /*InstanceName*/, FServiceConfigMcp& /*Config*/)

	static FMcpConfigurationDelegate& GetMcpConfigurationDelegate();
	static FMcpConfigOverrideDelegate& GetMcpConfigOverrideDelegate();

	const FServicePermissionsMcp* GetServicePermissionsByName(const FString& Name) const;
	const FServicePermissionsMcp* GetServicePermissionsById(const FString& Id) const;
	void AddServicePermissions(const FServicePermissionsMcp& NewPerms);

	void UpdateFromIni(const FString& ConfigSection);
	void UpdateFromDelegate(const FString& ConfigSection, const FName& InstanceName);
	bool operator==(const FServiceConfigMcp& Other) const;

private:
	void UpdateOverride();

public:
	FString McpConfigOverride;
	FString AppName;
	FString BackendEnvironment;
	FString Protocol;
	FString Domain;
	FString ServiceName;
	FString EngineName;
	FString RedirectUrl;
	TArray<FServicePermissionsMcp> ServicePermissions;
	FHttpRetrySystem::FRetryLimitCountSetting HttpRetryLimit;
	FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting HttpRetryTimeout;
	FHttpRetrySystem::FRetryResponseCodes HttpRetryResponseCodes;
	FString GameName;
	FString GameBackend;
	bool bIsPublicFacing;
	FString ServiceAvailabilityId;
	bool bShouldCheckServiceAvailability;
	FString GlobalChatChannel;
};
