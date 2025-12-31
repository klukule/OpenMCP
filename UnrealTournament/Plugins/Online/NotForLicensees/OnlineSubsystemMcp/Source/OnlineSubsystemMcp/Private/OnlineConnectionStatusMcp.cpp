#include "OnlineSubsystemMcpPCH.h"
#include "OnlineConnectionStatusMcp.h"

#include "HttpModule.h"

FOnlineConnectionStatusMcp::FOnlineConnectionStatusMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineConnectionStatusMcp")),
	  bEnablePing(true),
	  HttpPingInterval(60.0f),
	  HttpPingCountdown(0.0f)
{
	GConfig->GetFloat(*IniSectionName, TEXT("HttpPingInterval"), HttpPingInterval, GEngineIni);
	GConfig->GetBool(*IniSectionName, TEXT("bEnablePing"), bEnablePing, GEngineIni);
}

void FOnlineConnectionStatusMcp::StartConnectionPing()
{
	if (!bEnablePing || HttpRequest.IsValid()) return;

	HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineConnectionStatusMcp::Ping_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl());
	HttpRequest->SetVerb("GET");
	HttpPingCountdown = 0.0f;
}

void FOnlineConnectionStatusMcp::StopConnectionPing()
{
	if (HttpRequest.IsValid())
	{
		HttpRequest->CancelRequest();
		HttpRequest = nullptr;
	}
}

void FOnlineConnectionStatusMcp::Tick(float DeltaTime)
{
	if (HttpRequest.IsValid())
	{
		if (HttpRequest->GetStatus() != EHttpRequestStatus::Succeeded)
		{
			HttpPingCountdown -= DeltaTime;
			if (HttpPingCountdown <= 0.0f)
			{
				HttpRequest->ProcessRequest();
			}
		}
	}
}

void FOnlineConnectionStatusMcp::Ping_HttpRequestComplete(FHttpRequestPtr InHttpRequest, FHttpResponsePtr InHttpResponse, bool bSucceeded)
{
	FMcpQueryResult McpResult;
	ProcessConnectionStatus(InHttpRequest, InHttpResponse, bSucceeded, McpResult);
}
