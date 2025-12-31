#include "OnlineSubsystemMcpPCH.h"
#include "GameServiceMcp.h"

FGameServiceMcp::FGameServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName)
	: FBaseServiceMcp(InSubsystem, InIniSectionName)
{
}

void FGameServiceMcp::UpdateServiceConfigFromDefaultIni()
{
	ConfigMcp.UpdateFromIni(TEXT("OnlineSubsystemMcp.GameServiceMcp"));
}

FString FGameServiceMcp::GetBaseUrl()
{
	return FBaseServiceMcp::GetBaseUrl();
}
