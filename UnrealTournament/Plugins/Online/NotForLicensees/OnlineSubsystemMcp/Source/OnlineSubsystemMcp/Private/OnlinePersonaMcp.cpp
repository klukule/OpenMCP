#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlinePersonaMcp.h"

#include "GenericPlatformHttp.h"

FOnlinePersonaMcp::FOnlinePersonaMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlinePersonaMcp")),
	  QueryUserIdMappingUrl(TEXT("/api/public/account/lookup?q=`name"))
{
	GConfig->GetString(*IniSectionName, TEXT("QueryUserIdMappingUrl"), QueryUserIdMappingUrl, GEngineIni);
}

bool FOnlinePersonaMcp::QueryUserIdMapping(const FUniqueNetId& UserId, const FString& DisplayNameOrEmail, const IOnlineUser::FOnQueryUserMappingComplete& Delegate)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid requesting userid");
	}
	else if (DisplayNameOrEmail.IsEmpty())
	{
		ErrorStr = TEXT("Empty identification string request");
	}
	else
	{
		for (auto Pair : UserIdMappingRequests)
		{
			if (Pair.Value.UserId == UserId)
			{
				ErrorStr = FString::Printf(TEXT("Already pending for requesting user=%s"), *UserId.ToDebugString());
				break;
			}
		}
	}

	if (ErrorStr.IsEmpty())
	{
		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserIdMappingRequests.Add(HttpRequest, {FUniqueNetIdString(UserId), DisplayNameOrEmail, Delegate});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlinePersonaMcp::QueryUserIdMapping_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + QueryUserIdMappingUrl.Replace(TEXT("`name"), *FGenericPlatformHttp::UrlEncode(DisplayNameOrEmail)));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("text/plain"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting QueryUserIdMapping request."));

		if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			UserIdMappingRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryUserIdMapping request failed. %s"), *ErrorStr);
	Delegate.ExecuteIfBound(false, UserId, DisplayNameOrEmail, FUniqueNetIdString(), ErrorStr);
	return false;
}

void FOnlinePersonaMcp::QueryUserIdMapping_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlinePersona.QueryUserIdMapping"));

	FPendingUserIdMapping PendingDisplayNameMapping = UserIdMappingRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMappedUserIdMcp MappedUserInfo;
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryUserIdMapping request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		if (!ResponseStr.IsEmpty())
		{
			if (MappedUserInfo.FromJson(ResponseStr))
			{
				bSuccess = true;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Invalid response payload: %s"), *ResponseStr);
			}
		}
		else
		{
			ErrorStr = TEXT("Empty response payload");
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryUserIdMapping request failed. %s"), *ErrorStr);
	}

	PendingDisplayNameMapping.Delegate.ExecuteIfBound(bSuccess, PendingDisplayNameMapping.UserId, PendingDisplayNameMapping.DisplayNameOrEmail, FUniqueNetIdString(MappedUserInfo.UserId), ErrorStr);
}
