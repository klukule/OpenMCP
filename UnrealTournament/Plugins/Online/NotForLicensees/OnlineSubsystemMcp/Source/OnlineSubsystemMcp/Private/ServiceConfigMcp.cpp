#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "ServiceConfigMcp.h"

const FString FServicePermissionsMcp::DefaultClient = TEXT("Client");
const FString FServicePermissionsMcp::DefaultServer = TEXT("DedicatedServer");
const FString FServicePermissionsMcp::DefaultPurchaseClient = TEXT("PurchaseClient");

FServicePermissionsMcp::FServicePermissionsMcp(const FString& InName, const FString& InId, const FString& InKey)
	: Name(InName),
	  Id(InId),
	  Key(InKey)
{
}

bool FServicePermissionsMcp::ParseConfig(const FString& ConfigStr)
{
	if (!FParse::Value(*ConfigStr, TEXT("Name="), Name)) return false;
	if (!FParse::Value(*ConfigStr, TEXT("Id="), Id)) return false;
	if (!FParse::Value(*ConfigStr, TEXT("Key="), Key)) return false;

	Name = Name.Trim().TrimTrailing();
	Id = Id.Trim().TrimTrailing();
	Key = Key.Trim().TrimTrailing();

	return true;
}

bool FServicePermissionsMcp::operator ==(const FServicePermissionsMcp& Other) const
{
	return Name == Other.Name && Id == Other.Id && Key == Other.Key;
}

FServiceConfigMcp::FServiceConfigMcp()
	: Protocol("http"),
	  Domain("localhost:8080"),
	  EngineName("UE4"),
	  bIsPublicFacing(false),
	  bShouldCheckServiceAvailability(false)
{
}

FServiceConfigMcp::FMcpConfigurationDelegate& FServiceConfigMcp::GetMcpConfigurationDelegate()
{
	static FMcpConfigurationDelegate Delegate;
	return Delegate;
}

FServiceConfigMcp::FMcpConfigOverrideDelegate& FServiceConfigMcp::GetMcpConfigOverrideDelegate()
{
	static FMcpConfigOverrideDelegate Delegate;
	return Delegate;
}

const FServicePermissionsMcp* FServiceConfigMcp::GetServicePermissionsByName(const FString& Name) const
{
	for (const FServicePermissionsMcp& Permission : ServicePermissions) if (Permission.Name == Name) return &Permission;
	return nullptr;
}

const FServicePermissionsMcp* FServiceConfigMcp::GetServicePermissionsById(const FString& Id) const
{
	for (const FServicePermissionsMcp& Permission : ServicePermissions) if (Permission.Id == Id) return &Permission;
	return nullptr;
}

void FServiceConfigMcp::AddServicePermissions(const FServicePermissionsMcp& NewPerms)
{
	ServicePermissions.AddUnique(NewPerms);
}

void FServiceConfigMcp::UpdateFromIni(const FString& ConfigSection)
{
	FString IniSection = ConfigSection;
	UpdateOverride();

	if (McpConfigOverride.Len() > 0) IniSection = McpConfigOverride;

	GConfig->GetString(*IniSection, TEXT("AppName"), AppName, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("BackendEnvironment"), BackendEnvironment, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("GameBackend"), GameBackend, GEngineIni);
	GConfig->GetBool(*IniSection, TEXT("IsPublicFacing"), bIsPublicFacing, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("Protocol"), Protocol, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("Domain"), Domain, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("ServiceName"), ServiceName, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("GameName"), GameName, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("EngineName"), EngineName, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("ServiceAvailabilityId"), ServiceAvailabilityId, GEngineIni);
	GConfig->GetBool(*IniSection, TEXT("ShouldCheckServiceAvailability"), bShouldCheckServiceAvailability, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("GlobalChatChannel"), GlobalChatChannel, GEngineIni);
	GConfig->GetString(*IniSection, TEXT("RedirectUrl"), RedirectUrl, GEngineIni);

	TArray<FString> ServicePermissionsVals;
	GConfig->GetArray(*IniSection, TEXT("ServicePermissions"), ServicePermissionsVals, GEngineIni);
	for (FString ServicePermission : ServicePermissionsVals)
	{
		FServicePermissionsMcp Permission("", "", "");
		Permission.ParseConfig(ServicePermission);
		AddServicePermissions(Permission);
	}

	int HttpRetryLimitVal;
	if (GConfig->GetInt(*IniSection, TEXT("HttpRetryLimit"), HttpRetryLimitVal, GEngineIni) && HttpRetryLimitVal > 0)
	{
		HttpRetryLimit = FHttpRetrySystem::FRetryLimitCountSetting(HttpRetryLimitVal);
	}

	double HttpRetryTimeoutVal;
	if (GConfig->GetDouble(*IniSection, TEXT("HttpRetryTimeout"), HttpRetryTimeoutVal, GEngineIni) && HttpRetryTimeoutVal > 0)
	{
		HttpRetryTimeout = FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting(HttpRetryTimeoutVal);
	}

	TArray<FString> HttpResponseCodeVals;
	GConfig->GetArray(*IniSection, TEXT("HttpRetryResponseCodes"), HttpResponseCodeVals, GEngineIni);
	for (FString CodeStr : HttpResponseCodeVals)
	{
		int Code = FCString::Atoi(*CodeStr);
		if (Code > 0)
			HttpRetryResponseCodes.Add(Code);
	}
}

void FServiceConfigMcp::UpdateFromDelegate(const FString& ConfigSection, const FName& InstanceName)
{
	if (GetMcpConfigurationDelegate().IsBound())
	{
		UpdateOverride();
		GetMcpConfigurationDelegate().Execute(ConfigSection, McpConfigOverride, InstanceName, *this);
	}
}

bool FServiceConfigMcp::operator==(const FServiceConfigMcp& Other) const
{
	if (McpConfigOverride != Other.McpConfigOverride) return false;
	if (AppName != Other.AppName) return false;
	if (BackendEnvironment != Other.BackendEnvironment) return false;
	if (Protocol != Other.Protocol) return false;
	if (Domain != Other.Domain) return false;
	if (ServiceName != Other.ServiceName) return false;
	if (EngineName != Other.EngineName) return false;
	if (RedirectUrl != Other.RedirectUrl) return false;
	if (ServicePermissions != Other.ServicePermissions) return false;
	if (GameName != Other.GameName) return false;
	if (GameBackend != Other.GameBackend) return false;
	if (ServiceAvailabilityId != Other.ServiceAvailabilityId) return false;
	if (GlobalChatChannel != Other.GlobalChatChannel) return false;
	return true;
}

void FServiceConfigMcp::UpdateOverride()
{
	if (GetMcpConfigOverrideDelegate().IsBound())
	{
		McpConfigOverride = GetMcpConfigOverrideDelegate().Execute();
		return;
	}

	FParse::Value(FCommandLine::Get(), TEXT("EPICAPP="), McpConfigOverride);
	if (McpConfigOverride.Len() > 0) return;

	FParse::Value(FCommandLine::Get(), TEXT("EPICENV="), McpConfigOverride);
	if (McpConfigOverride.Len() > 0) return;

	FParse::Value(FCommandLine::Get(), TEXT("MCPCONFIG="), McpConfigOverride);
}
