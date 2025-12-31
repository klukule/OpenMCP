#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "BaseServiceMcp.h"

#include "Base64.h"
#include "HttpModule.h"

FBaseServiceMcp::FBaseServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName)
	: McpSubsystem(InSubsystem),
	  IniSectionName(InIniSectionName),
	  ConnectionStatus(EOnlineServerConnectionStatus::Normal),
	  QueryBackendVersionUrl(TEXT("/api/version")) {}

void FBaseServiceMcp::Init()
{
	UpdateConfiguration();
	UpdateServiceConfig(true);
}

void FBaseServiceMcp::PreUnload()
{
	// Empty
}

void FBaseServiceMcp::Shutdown()
{
	// Empty
}

TSharedRef<FOnlineHttpRequest> FBaseServiceMcp::CreateOnlineHttpRequest() const
{
	return McpSubsystem->CreateRequest(ConfigMcp.HttpRetryLimit, ConfigMcp.HttpRetryTimeout, ConfigMcp.HttpRetryResponseCodes);
}

const FServiceConfigMcp& FBaseServiceMcp::GetMcpConfiguration() const
{
	return ConfigMcp;
}

const FBackendVersion& FBaseServiceMcp::GetBackendVersion()
{
	return BackendVersion;
}

void FBaseServiceMcp::SetCommonRequestHeaders(const TSharedRef<IHttpRequest>& HttpRequest) const
{
	if (HttpRequest->GetHeader(EPIC_CORRELATION_HEADER).IsEmpty())
	{
		HttpRequest->SetHeader(EPIC_CORRELATION_HEADER, FString::Printf(TEXT("UE4-%s"), *FGuid::NewGuid().ToString()));
	}
}

bool FBaseServiceMcp::GetAppClientAuth(FString& OutAuthStr) const
{
	return GetClientAuth(McpSubsystem->GetClientId(), OutAuthStr);
}

bool FBaseServiceMcp::GetUserPurchaseAuth(const FUniqueNetId& UserId, FString& OutAuthToken) const
{
	const TSharedPtr<FUserOnlineAccountMcp> OnlineAccount = McpSubsystem->GetMcpIdentityService()->GetUserAccountMcp(UserId);
	if (OnlineAccount.IsValid() && OnlineAccount->AuthTokenPurchase.HasValidAccessToken())
	{
		OutAuthToken = TEXT("Bearer ") + OnlineAccount->AuthTokenPurchase.AccessToken;
		return true;
	}
	OutAuthToken = TEXT("");
	return false;
}

bool FBaseServiceMcp::GetClientAuth(const FString& ClientId, FString& OutClientAuth) const
{
	const FString ClientAuthStr = McpSubsystem->GetMcpIdentityService()->GetClientAuthTokenStr(ClientId);
	if (ClientAuthStr.IsEmpty()) return false;

	OutClientAuth = TEXT("Bearer ") + ClientAuthStr;
	return true;
}

bool FBaseServiceMcp::GetUserAuth(const FUniqueNetId& UserId, FString& OutUserAuth) const
{
	if (McpSubsystem->UseServerPermissions())
	{
		const FServicePermissionsMcp* ServicePermissions = ConfigMcp.GetServicePermissionsByName(FServicePermissionsMcp::DefaultServer);
		if (ServicePermissions)
		{
			return GetClientAuth(ServicePermissions->Id, OutUserAuth);
		}
	}

	const TSharedPtr<FUserOnlineAccountMcp> OnlineAccount = McpSubsystem->GetMcpIdentityService()->GetUserAccountMcp(UserId);
	if (OnlineAccount.IsValid())
	{
		const FString AccessToken = OnlineAccount->GetAccessToken();
		if (!AccessToken.IsEmpty())
		{
			OutUserAuth = TEXT("Bearer ") + AccessToken;
			return true;
		}
	}

	return false;
}

FString FBaseServiceMcp::GetBasicAuth(const FString& ClientId) const
{
	FString Credentials;
	if (McpSubsystem->UseServerPermissions())
	{
		const FServicePermissionsMcp* ServicePermissions = ConfigMcp.GetServicePermissionsByName(FServicePermissionsMcp::DefaultServer);
		if (ServicePermissions)
		{
			Credentials = ServicePermissions->Id + TEXT(":") + ServicePermissions->Key;
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Missing server permissions. id=%s"), *ClientId);
		}
	}

	if (Credentials.IsEmpty())
	{
		const FServicePermissionsMcp* ServicePermissions = ConfigMcp.GetServicePermissionsById(ClientId);
		if (ServicePermissions)
		{
			Credentials = ServicePermissions->Id + TEXT(":") + ServicePermissions->Key;
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Missing client permissions. id=%s"), *ClientId);
		}
	}

	return TEXT("Basic ") + FBase64::Encode(Credentials);
}

void FBaseServiceMcp::UpdateServiceConfig(const bool bInit)
{
	const FServiceConfigMcp OldConfig = ConfigMcp;

	// Load default config
	ConfigMcp.ServicePermissions.Empty();
	ConfigMcp.UpdateFromDelegate(IniSectionName, McpSubsystem->GetInstanceName());
	ConfigMcp.UpdateFromIni(TEXT("OnlineSubsystemMcp.BaseServiceMcp"));

	UpdateServiceConfigFromDefaultIni();

	if (!IniSectionName.IsEmpty())
	{
		ConfigMcp.UpdateFromIni(IniSectionName);
	}

	// Re-initialize if config changed
	if (!bInit && !(OldConfig == ConfigMcp))
	{
		Shutdown();
		Init();
	}
}

void FBaseServiceMcp::QueryBackendVersion(const FOnQueryBackendVersionComplete& Delegate)
{
	FString ErrorStr;
	if (ValidateBackendVersionRequest(ErrorStr))
	{
		const TSharedPtr<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		PendingBackendVersionRequest.HttpRequest = HttpRequest;
		PendingBackendVersionRequest.CompletionDelegate = Delegate;

		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FBaseServiceMcp::QueryBackendVersion_HttpRequestComplete);

		HttpRequest->SetURL(GetBaseUrl() + QueryBackendVersionUrl);
		HttpRequest->SetVerb(TEXT("GET"));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

		if (McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest.ToSharedRef(), ErrorStr))
		{
			UE_LOG_ONLINE(Verbose, TEXT("Started QueryBackendVersion request as application client."));
			return;
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryBackendVersion request failed. %s"), *ErrorStr);

	Delegate.ExecuteIfBound(false, FBackendVersion(), ErrorStr);

	PendingBackendVersionRequest.HttpRequest.Reset();
	PendingBackendVersionRequest.CompletionDelegate.Unbind();
}

void FBaseServiceMcp::QueryBackendVersion_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("QueryBackendVersion"));

	FBackendVersion LocalBackendVersion;
	FMcpQueryResult McpResult;
	FString ErrorStr;

	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryBackendVersion request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		if (HttpResponse->GetResponseCode() > 206)
		{
			ErrorStr = FString::Printf(TEXT("Invalid response. code=%d error=%s"), HttpResponse->GetResponseCode(), *ResponseStr);
		}
		else if (!LocalBackendVersion.FromJson(ResponseStr))
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty()) UE_LOG_ONLINE(Warning, TEXT("QueryBackendVersion request failed. %s"), *ErrorStr);

	PendingBackendVersionRequest.CompletionDelegate.ExecuteIfBound(bSucceeded, LocalBackendVersion, ErrorStr);

	PendingBackendVersionRequest.HttpRequest.Reset();
	PendingBackendVersionRequest.CompletionDelegate.Unbind();
}

bool FBaseServiceMcp::ValidateBackendVersionRequest(FString& OutErrorStr) const
{
	if (PendingBackendVersionRequest.HttpRequest.IsValid())
	{
		OutErrorStr = FString::Printf(TEXT("Version request already pending for service=%s"), *ConfigMcp.ServiceName);
	}

	return OutErrorStr.IsEmpty();
}

FString FBaseServiceMcp::GetAppName()
{
	return ConfigMcp.AppName;
}

FString FBaseServiceMcp::GetBackendEnvironment()
{
	return ConfigMcp.BackendEnvironment;
}

FString FBaseServiceMcp::GetBaseUrl()
{
	return FString::Printf(TEXT("%s://%s/%s"), *ConfigMcp.Protocol, *ConfigMcp.Domain, *ConfigMcp.ServiceName);
}

FString FBaseServiceMcp::GetUserAgent()
{
	return FString::Printf(TEXT("game=%s engine=%s build=%s"), *ConfigMcp.GameName, *ConfigMcp.EngineName, FApp::GetBuildVersion());
}

bool FBaseServiceMcp::ProcessConnectionStatus(const FHttpRequestPtr& HttpRequest, const FHttpResponsePtr& HttpResponse, bool bSucceeded, FMcpQueryResult& McpResult) const
{
	McpResult.Parse(HttpResponse);
	EOnlineServerConnectionStatus::Type OldStatus = ConnectionStatus;
	EOnlineServerConnectionStatus::Type NewStatus = McpResult.GetConnectionStatusFromHttpResult();

	if (!McpResult.bSucceeded)
	{
		FString CorrelationId;
		if (HttpRequest.IsValid()) CorrelationId = HttpRequest->GetHeader(EPIC_CORRELATION_HEADER);
		if (CorrelationId.IsEmpty() && HttpResponse.IsValid()) CorrelationId = HttpResponse->GetHeader(EPIC_CORRELATION_HEADER);

		UE_LOG_ONLINE(Warning, TEXT("Invalid response. CorrId=%s code=%d errorcode=%s errormessage=%s errorraw=%s"), CorrelationId.IsEmpty() ? TEXT("0") : *CorrelationId, McpResult.HttpResult, *McpResult.ErrorCode, *McpResult.ErrorMessage.ToString(), * McpResult.ErrorRaw);

		if (McpResult.HttpResult == 401)
		{
			if (McpResult.ErrorCode.StartsWith(TEXT("errors.com.epicgames.common.oauth.invalid_token")))
			{
				// Do not degrade service status for expired or invalid tokens unless they're locally provided
				const FOnlineIdentityMcpPtr IdentityInt = McpSubsystem->GetMcpIdentityService();
				if (IdentityInt.IsValid() && !IdentityInt->IsLocalAuthToken(HttpRequest))
				{
					NewStatus = OldStatus;
				}
			}
			else if (McpResult.ErrorCode.StartsWith("errors.com.epicgames.account_server.token_verification_failed"))
			{
				const FOnlineIdentityMcpPtr IdentityInt = McpSubsystem->GetMcpIdentityService();
				if (IdentityInt.IsValid())
				{
					IdentityInt->HandleConnectionDenied(HttpRequest, HttpResponse, bSucceeded, McpResult);
				}
			}
		}
	}

	McpSubsystem->ServiceStatusUpdated(*this, NewStatus);
	return McpResult.bSucceeded;
}

FString FBaseServiceMcp::AppendPageUrl(const FString& Url, const FPagedQuery& Page) const
{
	if (Page.Start >= 0 && Page.Count >= 0)
	{
		return Url + (!Url.Contains(TEXT("?")) ? TEXT("?") : TEXT("&")) + FString::Printf(TEXT("start=%d&count=%d"), Page.Start, Page.Count);
	}
	else
	{
		return Url;
	}
}

FString FBaseServiceMcp::AppendRegionUrl(const FString& Url, const FRegionInfo& Region) const
{
	if (Region.Country.IsEmpty() && Region.Locale.IsEmpty())
	{
		return Url;
	}

	bool bIsFirst = !Url.Contains(TEXT("?"));
	FString Result = Url;

	if (!Region.Country.IsEmpty())
	{
		Result += bIsFirst ? TEXT("?") : TEXT("&");
		Result += FString::Printf(TEXT("country=%s"), *Region.Country);
		bIsFirst = false;
	}

	if (!Region.Locale.IsEmpty())
	{
		Result += bIsFirst ? TEXT("?") : TEXT("&");
		Result += FString::Printf(TEXT("locale=%s"), *Region.Locale);
	}
	return Result;
}

void FBaseServiceMcp::UpdateServiceConfigFromDefaultIni()
{
	// Empty
}

void FBaseServiceMcp::UpdateConfiguration()
{
	// Empty
}
