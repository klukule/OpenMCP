#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineTimeMcp.h"

#include "HttpModule.h"

FOnlineTimeMcp::FOnlineTimeMcp(FOnlineSubsystemMcp* InSubsystem)
	: FGameServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineTimeMcp")),
	  TimeStampUrl(TEXT("/api/3/timestamp")),
	  HttpRequest(FHttpModule::Get().CreateRequest())
{
	GConfig->GetString(*IniSectionName, TEXT("TimeStampUrl"), TimeStampUrl, GEngineIni);

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineTimeMcp::HttpRequestComplete);
	HttpRequest->SetURL(FGameServiceMcp::GetBaseUrl() + TimeStampUrl);
	HttpRequest->SetVerb(TEXT("GET"));
}

bool FOnlineTimeMcp::QueryServerUtcTime()
{
	if (HttpRequest->GetStatus() != EHttpRequestStatus::Succeeded)
	{
		return HttpRequest->ProcessRequest();
	}

	UE_LOG_ONLINE(Warning, TEXT("Still processing previous server time request."));
	return false;
}

FString FOnlineTimeMcp::GetLastServerUtcTime()
{
	return LastServerUtcTime;
}

void FOnlineTimeMcp::HttpRequestComplete(FHttpRequestPtr InHttpRequest, FHttpResponsePtr InHttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(InHttpRequest, TEXT("OnlineTime.QueryTimestamp"));

	bool bSuccess = false;

	FString ResponseStr;
	FString ErrorStr;
	FMcpQueryResult McpResult;

	if (ProcessConnectionStatus(InHttpRequest, InHttpResponse, bSucceeded, McpResult))
	{
		ResponseStr = InHttpResponse->GetContentAsString();
		if (ResponseStr.Contains(TEXT(":")))
		{
			LastServerUtcTime = ResponseStr;
			bSuccess = true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Server time request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryServerUtcTimeCompleteDelegates(bSuccess, ResponseStr, ErrorStr);
}
