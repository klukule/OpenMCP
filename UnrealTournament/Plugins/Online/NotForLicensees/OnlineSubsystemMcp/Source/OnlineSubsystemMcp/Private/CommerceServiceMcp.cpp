#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "CommerceServiceMcp.h"

FCommerceServiceMcp::FCommerceServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName)
	: FBaseServiceMcp(InSubsystem, InIniSectionName)
{
	GConfig->GetString(*IniSectionName, TEXT("EpicStore"), EnvironmentOverride, GEngineIni);
	FParse::Value(FCommandLine::Get(), TEXT("EPICSTORE="), EnvironmentOverride);
	UE_LOG_ONLINE(Log, TEXT("FCommerceServiceMcp: EpicStore=%s"), *EnvironmentOverride);
}

void FCommerceServiceMcp::UpdateServiceConfigFromDefaultIni()
{
	ConfigMcp.UpdateFromIni(TEXT("OnlineSubsystemMcp.CommerceServiceMcp"));
}

FString FCommerceServiceMcp::GetBaseUrl()
{
	return FBaseServiceMcp::GetBaseUrl();
}

TSharedRef<FOnlineHttpRequest> FCommerceServiceMcp::CreateOnlineHttpRequest() const
{
	TSharedRef<FOnlineHttpRequest> Request = FBaseServiceMcp::CreateOnlineHttpRequest();
	if (!EnvironmentOverride.IsEmpty())
	{
		Request->SetHeader(EPIC_ENVIRONMENT_HEADER, EnvironmentOverride);
	}
	return Request;
}
