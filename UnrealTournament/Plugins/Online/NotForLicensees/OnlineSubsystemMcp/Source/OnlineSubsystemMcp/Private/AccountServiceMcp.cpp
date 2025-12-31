#include "OnlineSubsystemMcpPCH.h"
#include "AccountServiceMcp.h"

FAccountServiceMcp::FAccountServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName)
	: FBaseServiceMcp(InSubsystem, InIniSectionName) {}

FString FAccountServiceMcp::GetBaseUrl()
{
	return FBaseServiceMcp::GetBaseUrl();
}

void FAccountServiceMcp::UpdateServiceConfigFromDefaultIni()
{
	ConfigMcp.UpdateFromIni(TEXT("OnlineSubsystemMcp.AccountServiceMcp"));
}

FString FAccountServiceMcp::GetRedirectUrl() const
{
	if (ConfigMcp.RedirectUrl.IsEmpty()) return TEXT("");
	return ConfigMcp.Protocol + TEXT("://") + ConfigMcp.RedirectUrl;
}
