#include "OnlineSubsystemMcpPCH.h"
#include "OnlineContentControlsServiceMcp.h"

DEFINE_LOG_CATEGORY_STATIC(LogOnlineContentControlsService, Log, All);

namespace OnlineContentControlsServiceMcpErrors
{
	FOnlineError FailedToParseJson = FOnlineError(TEXT("FailedToParseJson"));
	FOnlineError InvalidJsonType = FOnlineError(TEXT("InvalidJsonType"));
	FOnlineError InvalidPin = FOnlineError(TEXT("InvalidPin"));
	FOnlineError NoGameSession = FOnlineError(TEXT("NoGameSession"));
	FOnlineError NoSessionInterface = FOnlineError(TEXT("NoSessionInterface"));
	FOnlineError NoUserId = FOnlineError(TEXT("NoUserId"));
	FOnlineError Success = FOnlineError(true);
	FOnlineError Unknown = FOnlineError(TEXT("Unknown"));
}

// ----------------------------------------------------------------------------------------------------
// FContentControlsServiceCreateUserParams

struct FContentControlsServiceCreateUserParams : FOnlineJsonSerializable
{
	FString PrincipalId;
	FString Pin;
	FString PinConfirm;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("principalId", PrincipalId);
		ONLINE_JSON_SERIALIZE("pin", Pin);
		ONLINE_JSON_SERIALIZE("pinConfirm", PinConfirm);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsServiceVerifyUserParams

struct FContentControlsServiceVerifyUserParams : FOnlineJsonSerializable
{
	FString Pin;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("pin", Pin);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsServiceUpdateRulesParams

struct FContentControlsServiceUpdateRulesParams : FContentControlsRules
{
	FString Pin;

	BEGIN_ONLINE_JSON_SERIALIZER
		FContentControlsRules::Serialize(Serializer, bFlatObject);
		ONLINE_JSON_SERIALIZE("pin", Pin);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FOnlineContentControlsServiceMcp

FOnlineContentControlsServiceMcp::FOnlineContentControlsServiceMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineContentControlsServiceMcp")),
	  DownloadUserUrl("/'UserId"),
	  CreateUserUrl(""),
	  VerifyUserUrl("/'UserId/verify-pin"),
	  DownloadRulesUrl("/'UserId/rules/namespaces/'Namespace"),
	  UpdateRulesUrl("/'UserId/rules/namespaces/'Namespace") {}

void FOnlineContentControlsServiceMcp::UpdateConfiguration()
{
	GConfig->GetString(*IniSectionName, TEXT("DownloadUserUrl"), DownloadUserUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("CreateUserUrl"), CreateUserUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("VerifyUserUrl"), VerifyUserUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("DownloadRulesUrl"), DownloadRulesUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("UpdateRulesUrl"), UpdateRulesUrl, GEngineIni);
}

TSharedPtr<const FUniqueNetId> FOnlineContentControlsServiceMcp::GetUserId(int ControllerId) const
{
	const FOnlineIdentityMcpPtr IdentityInt = McpSubsystem->GetMcpIdentityService();
	if (IdentityInt.IsValid())
	{
		return IdentityInt->GetUniquePlayerId(ControllerId);
	}
	return nullptr;
}

void FOnlineContentControlsServiceMcp::DownloadUser(int ControllerId, const FOnContentControlsServiceDownloadUserComplete& Callback)
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUserId(ControllerId);
	if (UserId.IsValid())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		HttpRequest->OnProcessRequestComplete().BindThreadSafeSP(this, &FOnlineContentControlsServiceMcp::DownloadUser_HttpRequestComplete, Callback);
		HttpRequest->SetURL(GetBaseUrl() + DownloadUserUrl.Replace(TEXT("'UserId"), *FPlatformHttp::UrlEncode(UserId->ToString())));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG(LogOnlineContentControlsService, Log, TEXT("Starting download user: %s"), *HttpRequest->GetURL());

		FString ErrorStr;
		if (!McpSubsystem->ProcessRequest(*this, *UserId, HttpRequest, ErrorStr))
		{
			UE_LOG(LogOnlineContentControlsService, Error, TEXT("Failed to send download user request: %s"), *ErrorStr);
			McpSubsystem->ExecuteNextTick([ErrorStr, Callback]()
			{
				Callback.ExecuteIfBound(FOnlineError(ErrorStr), FContentControlsDownloadUserResult());
			});
		}
	}
	else
	{
		McpSubsystem->ExecuteNextTick([Callback]()
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId, FContentControlsDownloadUserResult());
		});
	}
}

void FOnlineContentControlsServiceMcp::CreateUser(int ControllerId, FString Pin, FString PinConfirm, const FOnContentControlsServiceCreateUserComplete& Callback)
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUserId(ControllerId);
	if (UserId.IsValid())
	{
		FContentControlsServiceCreateUserParams CreateUserParams;
		CreateUserParams.PrincipalId = UserId->ToString();
		CreateUserParams.Pin = Pin;
		CreateUserParams.PinConfirm = PinConfirm;

		const FString CreateUserJson = CreateUserParams.ToJson();

		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		HttpRequest->OnProcessRequestComplete().BindThreadSafeSP(this, &FOnlineContentControlsServiceMcp::CreateUser_HttpRequestComplete, Callback);
		HttpRequest->SetURL(GetBaseUrl() + CreateUserUrl);
		HttpRequest->SetVerb(TEXT("POST"));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetContentAsString(CreateUserJson);

		UE_LOG(LogOnlineContentControlsService, Log, TEXT("Starting create user: %s %s"), *HttpRequest->GetURL(), *CreateUserJson);

		FString ErrorStr;
		if (!McpSubsystem->ProcessRequest(*this, *UserId, HttpRequest, ErrorStr))
		{
			UE_LOG(LogOnlineContentControlsService, Error, TEXT("Failed to send create user request: %s"), *ErrorStr);
			McpSubsystem->ExecuteNextTick([ErrorStr, Callback]()
			{
				Callback.ExecuteIfBound(FOnlineError(ErrorStr));
			});
		}
	}
	else
	{
		McpSubsystem->ExecuteNextTick([Callback]()
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId);
		});
	}
}

void FOnlineContentControlsServiceMcp::VerifyUser(int ControllerId, FString Pin, const FOnContentControlsServiceVerifyUserComplete& Callback)
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUserId(ControllerId);
	if (UserId.IsValid())
	{
		FContentControlsServiceVerifyUserParams VerifyUserParams;
		VerifyUserParams.Pin = Pin;

		const FString VerifyUserJson = VerifyUserParams.ToJson();

		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		HttpRequest->OnProcessRequestComplete().BindThreadSafeSP(this, &FOnlineContentControlsServiceMcp::VerifyUser_HttpRequestComplete, Callback);
		HttpRequest->SetURL(GetBaseUrl() + VerifyUserUrl.Replace(TEXT("'UserId"), *FPlatformHttp::UrlEncode(UserId->ToString())));
		HttpRequest->SetVerb(TEXT("POST"));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetContentAsString(VerifyUserJson);

		UE_LOG(LogOnlineContentControlsService, Log, TEXT("Starting verify user: %s %s"), *HttpRequest->GetURL(), *VerifyUserJson);

		FString ErrorStr;
		if (!McpSubsystem->ProcessRequest(*this, *UserId, HttpRequest, ErrorStr))
		{
			UE_LOG(LogOnlineContentControlsService, Error, TEXT("Failed to send verify user request: %s"), *ErrorStr);
			McpSubsystem->ExecuteNextTick([ErrorStr, Callback]()
			{
				Callback.ExecuteIfBound(FOnlineError(ErrorStr));
			});
		}
	}
	else
	{
		McpSubsystem->ExecuteNextTick([Callback]()
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId);
		});
	}
}

void FOnlineContentControlsServiceMcp::DownloadRules(int ControllerId, FString Namespace, const FOnContentControlsServiceDownloadRulesComplete& Callback)
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUserId(ControllerId);
	if (UserId.IsValid())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		HttpRequest->OnProcessRequestComplete().BindThreadSafeSP(this, &FOnlineContentControlsServiceMcp::DownloadRules_HttpRequestComplete, Callback);
		HttpRequest->SetURL(GetBaseUrl() + DownloadRulesUrl.Replace(TEXT("'UserId"), *FPlatformHttp::UrlEncode(UserId->ToString())).Replace(TEXT("'Namespace"), *FPlatformHttp::UrlEncode(Namespace)));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG(LogOnlineContentControlsService, Log, TEXT("Starting download rules: %s"), *HttpRequest->GetURL());

		FString ErrorStr;
		if (!McpSubsystem->ProcessRequest(*this, *UserId, HttpRequest, ErrorStr))
		{
			UE_LOG(LogOnlineContentControlsService, Error, TEXT("Failed to send download rules request: %s"), *ErrorStr);
			McpSubsystem->ExecuteNextTick([ErrorStr, Callback]()
			{
				Callback.ExecuteIfBound(FOnlineError(ErrorStr), FContentControlsDownloadRulesResult());
			});
		}
	}
	else
	{
		McpSubsystem->ExecuteNextTick([Callback]()
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId, FContentControlsDownloadRulesResult());
		});
	}
}

void FOnlineContentControlsServiceMcp::UpdateRules(int ControllerId, FString Namespace, const FContentControlsRules& Rules, FString Pin, const FOnContentControlsServiceUpdateRulesComplete& Callback)
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUserId(ControllerId);
	if (UserId.IsValid())
	{
		FContentControlsServiceUpdateRulesParams UpdateRulesParams;// = {Rules, Pin}; (Not available until C++17)
		UpdateRulesParams.Disabled = Rules.Disabled;
		UpdateRulesParams.AllowedToAcquire = Rules.AllowedToAcquire;
		UpdateRulesParams.AllowedToMakePurchases = Rules.AllowedToMakePurchases;
		UpdateRulesParams.CanSeeMatureLanguage = Rules.CanSeeMatureLanguage;
		UpdateRulesParams.CanAcceptFriendRequest = Rules.CanAcceptFriendRequest;
		UpdateRulesParams.CanReceiveInGameItems = Rules.CanReceiveInGameItems;
		UpdateRulesParams.CanSeeThirdPartyNames = Rules.CanSeeThirdPartyNames;
		UpdateRulesParams.CanDisplayMyUsername = Rules.CanDisplayMyUsername;
		UpdateRulesParams.CanSeeOtherPlayersNames = Rules.CanSeeOtherPlayersNames;
		UpdateRulesParams.CanUseVoiceChat = Rules.CanUseVoiceChat;
		UpdateRulesParams.CanVoiceChatWithUnknowns = Rules.CanVoiceChatWithUnknowns;
		UpdateRulesParams.CanUseHousepartyCasting = Rules.CanUseHousepartyCasting;
		UpdateRulesParams.CanUseFortniteMedia = Rules.CanUseFortniteMedia;
		UpdateRulesParams.PlaytimeReportingFrequency = Rules.PlaytimeReportingFrequency;
		UpdateRulesParams.PurchaseReportingEnabled = Rules.PurchaseReportingEnabled;
		UpdateRulesParams.CanUseTextChat = Rules.CanUseTextChat;
		UpdateRulesParams.UgcViewing = Rules.UgcViewing;
		UpdateRulesParams.UgcSharing = Rules.UgcSharing;
		UpdateRulesParams.Pin = Pin;

		const FString UpdateRulesJson = UpdateRulesParams.ToJson();
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		HttpRequest->OnProcessRequestComplete().BindThreadSafeSP(this, &FOnlineContentControlsServiceMcp::UpdateRules_HttpRequestComplete, Callback);
		HttpRequest->SetURL(GetBaseUrl() + UpdateRulesUrl.Replace(TEXT("'UserId"), *FPlatformHttp::UrlEncode(UserId->ToString())).Replace(TEXT("'Namespace"), *FPlatformHttp::UrlEncode(Namespace)));
		HttpRequest->SetVerb(TEXT("POST"));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetContentAsString(UpdateRulesJson);

		UE_LOG(LogOnlineContentControlsService, Log, TEXT("Starting update rules: %s %s"), *HttpRequest->GetURL(), *UpdateRulesJson);

		FString ErrorStr;
		if (!McpSubsystem->ProcessRequest(*this, *UserId, HttpRequest, ErrorStr))
		{
			UE_LOG(LogOnlineContentControlsService, Error, TEXT("Failed to send update rules request: %s"), *ErrorStr);
			McpSubsystem->ExecuteNextTick([ErrorStr, Callback]()
			{
				// Callback.ExecuteIfBound(FOnlineError(ErrorStr), FContentControlsDownloadRulesResult());
				Callback.ExecuteIfBound(FOnlineError(ErrorStr));
			});
		}
	}
	else
	{
		McpSubsystem->ExecuteNextTick([Callback]()
		{
			// Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId, FContentControlsDownloadRulesResult());
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::NoUserId);
		});
	}
}

void FOnlineContentControlsServiceMcp::DownloadUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceDownloadUserComplete Callback)
{
	UE_LOG(LogOnlineContentControlsService, Log, TEXT("DownloadUser_HttpRequestComplete: bSucceeded=%d Status: %d %s"), bSucceeded, HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : -1, HttpResponse.IsValid() && HttpResponse->GetResponseCode() == 404 ? TEXT("(user has not set parental controls)") : TEXT(""));

	if (bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG(LogOnlineContentControlsService, Verbose, TEXT("DownloadUser_HttpRequestComplete: Response: %s"), *ResponseStr);

		FMcpQueryResult McpResult;
		TSharedPtr<FJsonValue> JsonRoot = McpResult.Parse(HttpResponse);
		if (McpResult.bSucceeded)
		{
			if (JsonRoot.IsValid() && JsonRoot->Type == EJson::Object)
			{
				FContentControlsDownloadUserResult Result;
				if (Result.FromJson(JsonRoot->AsObject()))
				{
					Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Success, Result);
				}
				else
				{
					Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::FailedToParseJson, FContentControlsDownloadUserResult());
				}
			}
			else
			{
				Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::InvalidJsonType, FContentControlsDownloadUserResult());
			}
		}
		else
		{
			Callback.ExecuteIfBound(McpResult, FContentControlsDownloadUserResult());
		}
	}
	else
	{
		Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Unknown, FContentControlsDownloadUserResult());
	}
}

void FOnlineContentControlsServiceMcp::CreateUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceCreateUserComplete Callback)
{
	UE_LOG(LogOnlineContentControlsService, Log, TEXT("CreateUser_HttpRequestComplete: bSucceeded=%d Status: %d"), bSucceeded, HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : -1);

	if (bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG(LogOnlineContentControlsService, Verbose, TEXT("CreateUser_HttpRequestComplete: Response: %s"), *ResponseStr);

		FMcpQueryResult McpResult;
		TSharedPtr<FJsonValue> JsonRoot = McpResult.Parse(HttpResponse);
		if (McpResult.bSucceeded)
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Success);
		}
		else
		{
			Callback.ExecuteIfBound(McpResult);
		}
	}
	else
	{
		Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Unknown);
	}
}

void FOnlineContentControlsServiceMcp::VerifyUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceVerifyUserComplete Callback)
{
	UE_LOG(LogOnlineContentControlsService, Log, TEXT("VerifyUser_HttpRequestComplete: bSucceeded=%d Status: %d"), bSucceeded, HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : -1);

	if (bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG(LogOnlineContentControlsService, Verbose, TEXT("VerifyUser_HttpRequestComplete: Response: %s"), *ResponseStr);

		FMcpQueryResult McpResult;
		TSharedPtr<FJsonValue> JsonRoot = McpResult.Parse(HttpResponse);
		if (McpResult.bSucceeded)
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Success);
		}
		else
		{
			Callback.ExecuteIfBound(McpResult);
		}
	}
	else
	{
		Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Unknown);
	}
}

void FOnlineContentControlsServiceMcp::DownloadRules_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceDownloadRulesComplete Callback)
{
	UE_LOG(LogOnlineContentControlsService, Log, TEXT("DownloadRules_HttpRequestComplete: bSucceeded=%d Status: %d"), bSucceeded, HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : -1);

	if (bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG(LogOnlineContentControlsService, Verbose, TEXT("DownloadRules_HttpRequestComplete: Response: %s"), *ResponseStr);

		FMcpQueryResult McpResult;
		TSharedPtr<FJsonValue> JsonRoot = McpResult.Parse(HttpResponse);
		if (McpResult.bSucceeded)
		{
			if (JsonRoot.IsValid() && JsonRoot->Type == EJson::Object)
			{
				FContentControlsDownloadRulesResult Result;
				if (Result.FromJson(JsonRoot->AsObject()))
				{
					Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Success, Result);
				}
				else
				{
					Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::FailedToParseJson, FContentControlsDownloadRulesResult());
				}
			}
			else
			{
				Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::InvalidJsonType, FContentControlsDownloadRulesResult());
			}
		}
		else
		{
			Callback.ExecuteIfBound(McpResult, FContentControlsDownloadRulesResult());
		}
	}
	else
	{
		Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Unknown, FContentControlsDownloadRulesResult());
	}
}

void FOnlineContentControlsServiceMcp::UpdateRules_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceUpdateRulesComplete Callback)
{
	UE_LOG(LogOnlineContentControlsService, Log, TEXT("UpdateRules_HttpRequestComplete: bSucceeded=%d Status: %d"), bSucceeded, HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : -1);
	
	if (bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG(LogOnlineContentControlsService, Verbose, TEXT("UpdateRules_HttpRequestComplete: Response: %s"), *ResponseStr);

		FMcpQueryResult McpResult;
		TSharedPtr<FJsonValue> JsonRoot = McpResult.Parse(HttpResponse);
		if (McpResult.bSucceeded)
		{
			Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Success);
		}
		else
		{
			Callback.ExecuteIfBound(McpResult);
		}
	}
	else
	{
		Callback.ExecuteIfBound(OnlineContentControlsServiceMcpErrors::Unknown);
	}
}
