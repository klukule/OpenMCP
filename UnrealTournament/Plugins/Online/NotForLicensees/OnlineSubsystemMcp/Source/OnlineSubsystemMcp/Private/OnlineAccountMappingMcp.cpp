#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineAccountMappingMcp.h"

// ----------------------------------------------------------------------------------------------------
// FExternalAuthCreateInfo

struct FExternalAuthCreateInfo : FExternalOnlineAccount, FOnlineJsonSerializable
{
	FExternalAuthCreateInfo(const FString& InType, const FString& InId, const FString& InToken)
		: FExternalOnlineAccount(InType, InId, InToken) {}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("authType", Type);
		ONLINE_JSON_SERIALIZE("externalAuthToken", Token);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FQueryExternalDisplayNameMappingsRequest


struct FQueryExternalDisplayNameMappingsRequest : FOnlineJsonSerializable
{
	FQueryExternalDisplayNameMappingsRequest(const FString& InAuthType, const TArray<FString>& InExternalDisplayNames)
		: AuthType(InAuthType),
		  ExternalDisplayNames(InExternalDisplayNames) {}


	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("authType", AuthType);
		ONLINE_JSON_SERIALIZE_ARRAY("displayNames", ExternalDisplayNames);
	END_ONLINE_JSON_SERIALIZER

private:
	FString AuthType;
	FJsonSerializableArray ExternalDisplayNames;
};

// ----------------------------------------------------------------------------------------------------
// FQueryExternalIdMappingsRequest

struct FQueryExternalIdMappingsRequest : FOnlineJsonSerializable
{
	FQueryExternalIdMappingsRequest(const FString& InAuthType, const TArray<FString>& InExternalIds)
		: AuthType(InAuthType),
		  ExternalIds(InExternalIds) {}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("authType", AuthType);
		ONLINE_JSON_SERIALIZE_ARRAY("ids", ExternalIds);
	END_ONLINE_JSON_SERIALIZER

	FString AuthType;
	FJsonSerializableArray ExternalIds;
};


// ----------------------------------------------------------------------------------------------------
// FOnlineAccountMappingMcp

uint32 FOnlineAccountMappingMcp::FPendingExternalIdMappings::NextRequestIdentifier = 0;

FOnlineAccountMappingMcp::FOnlineAccountMappingMcp(FOnlineSubsystemMcp* InSubsystem)
	: FAccountServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineAccountMappingMcp")),
	  AddExternalAccountUrl(TEXT("/api/public/account/`id/externalAuths")),
	  RemoveExternalAccountUrl(TEXT("/api/public/account/`id/externalAuths/`type")),
	  QueryExternalAccountsUrl(TEXT("/api/public/account/`id/externalAuths")),
	  QueryExternalAccountsByTypeUrl(TEXT("/api/public/account/`id/externalAuths/`type")),
	  QueryDisplayNameUrl(TEXT("/api/public/account/displayName/`name")),
	  QueryExternalIdMappingsByIdUrl(TEXT("/api/public/account/lookup/externalId")),
	  QueryExternalIdMappingsByDisplayNameUrl(TEXT("/api/public/account/lookup/externalDisplayName"))
{
	GConfig->GetString(*IniSectionName, TEXT("AddExternalAccountUrl"), AddExternalAccountUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("RemoveExternalAccountUrl"), RemoveExternalAccountUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryExternalAccountsUrl"), QueryExternalAccountsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryExternalAccountsByTypeUrl"), QueryExternalAccountsByTypeUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryDisplayNameUrl"), QueryDisplayNameUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryExternalIdMappingsByIdUrl"), QueryExternalIdMappingsByIdUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryExternalIdMappingsByDisplayNameUrl"), QueryExternalIdMappingsByDisplayNameUrl, GEngineIni);
}

bool FOnlineAccountMappingMcp::GetExternalAccounts(const FUniqueNetId& UserId, TArray<FExternalOnlineAccount>& OutExternalAccounts)
{
	if (!UserId.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("Invalid userid"));
		return false;
	}

	if (!ExternalAccountMappings.Contains(UserId.ToString()))
	{
		UE_LOG_ONLINE(VeryVerbose, TEXT("No account info found for user=%s"), *UserId.ToDebugString());
		return false;
	}

	OutExternalAccounts = ExternalAccountMappings[UserId.ToString()];
	return true;
}

bool FOnlineAccountMappingMcp::QueryExternalAccounts(const FUniqueNetId& UserId, const FString& ExternalAccountType)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}
	else
	{
		for (const auto& Request : AccountMappingRequests)
		{
			if (Request.Value.UserId == FUniqueNetIdString(UserId))
			{
				ErrorStr = FString::Printf(TEXT("Already pending for user=%s"), *UserId.ToDebugString());
				break;
			}
		}
	}

	if (ErrorStr.IsEmpty())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		AccountMappingRequests.Add(HttpRequest, FPendingAccountMapping(UserId));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccountMappingMcp::QueryExternalAccounts_HttpRequestComplete);

		FString Url = GetBaseUrl();
		if (ExternalAccountType.IsEmpty())
		{
			Url += QueryExternalAccountsUrl.Replace(TEXT("`id"), *UserId.ToString());
		}
		else
		{
			Url += QueryExternalAccountsByTypeUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`type"), *ExternalAccountType);
		}

		HttpRequest->SetURL(Url);
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting QueryExternalAccounts request."));

		if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			AccountMappingRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryExternalAccounts request failed. %s"), *ErrorStr);
	TriggerOnQueryExternalAccountsCompleteDelegates(false, UserId, ErrorStr);
	return false;
}

bool FOnlineAccountMappingMcp::AddExternalAccount(const FUniqueNetId& UserId, const FExternalOnlineAccount& ExternalAccount)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}
	else if (ExternalAccount.Type.IsEmpty() || ExternalAccount.Token.IsEmpty())
	{
		ErrorStr = TEXT("Invalid external account info specified");
	}
	else
	{
		for (const auto& Request : AccountMappingRequests)
		{
			if (Request.Value.UserId == FUniqueNetIdString(UserId))
			{
				ErrorStr = FString::Printf(TEXT("Already pending for user=%s"), *UserId.ToDebugString());
				break;
			}
		}
	}

	if (ErrorStr.IsEmpty())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		AccountMappingRequests.Add(HttpRequest, FPendingAccountMapping(UserId, ExternalAccount));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccountMappingMcp::AddExternalAccount_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + AddExternalAccountUrl.Replace(TEXT("`id"), *UserId.ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("POST"));

		FExternalAuthCreateInfo ExternalAccountMcp(ExternalAccount.Type, ExternalAccount.Id, ExternalAccount.Token);
		HttpRequest->SetContentAsString(ExternalAccountMcp.ToJson());

		UE_LOG_ONLINE(Verbose, TEXT("Starting AddExternalAccount request."));

		if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			AccountMappingRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("AddExternalAccount request failed. %s"), *ErrorStr);
	TriggerOnAddExternalAccountCompleteDelegates(false, UserId, ExternalAccount, ErrorStr);
	return false;
}

bool FOnlineAccountMappingMcp::RemoveExternalAccount(const FUniqueNetId& UserId, const FExternalOnlineAccount& ExternalAccount)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}
	else if (ExternalAccount.Type.IsEmpty())
	{
		ErrorStr = TEXT("Invalid external account info specified");
	}
	else
	{
		for (const auto& Request : AccountMappingRequests)
		{
			if (Request.Value.UserId == FUniqueNetIdString(UserId))
			{
				ErrorStr = FString::Printf(TEXT("Already pending for user=%s"), *UserId.ToDebugString());
				break;
			}
		}
	}

	if (ErrorStr.IsEmpty())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		AccountMappingRequests.Add(HttpRequest, FPendingAccountMapping(UserId, ExternalAccount));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccountMappingMcp::RemoveExternalAccount_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + RemoveExternalAccountUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`type"), *ExternalAccount.Type));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("DELETE"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting RemoveExternalAccount request."));

		if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			AccountMappingRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("RemoveExternalAccount request failed. %s"), *ErrorStr);
	TriggerOnRemoveExternalAccountCompleteDelegates(false, UserId, ExternalAccount, ErrorStr);
	return false;
}

TSharedPtr<const FUniqueNetId> FOnlineAccountMappingMcp::GetExternalIdMapping(const FExternalIdQueryOptions& QueryOptions, const FString& ExternalId)
{
	if (QueryOptions.bLookupByDisplayName)
	{
		const FExternalDisplayNameToUserIdMapping* Mappings = MappedExternalIdsByDisplayName.Find(QueryOptions.AuthType);
		if (Mappings)
		{
			const TSharedRef<const FUniqueNetId>* UserId = Mappings->Find(ExternalId);
			if (UserId)
			{
				return *UserId;
			}
		}
	}
	else
	{
		const FExternalIdToUserIdMapping* Mappings = MappedExternalIdsById.Find(QueryOptions.AuthType);
		if (Mappings)
		{
			const TSharedRef<const FUniqueNetId>* UserId = Mappings->Find(ExternalId);
			if (UserId)
			{
				return *UserId;
			}
		}
	}

	return nullptr;
}

void FOnlineAccountMappingMcp::GetExternalIdMappings(const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, TArray<TSharedPtr<const FUniqueNetId>>& OutIds)
{
	if (QueryOptions.bLookupByDisplayName)
	{
		const FExternalDisplayNameToUserIdMapping* Mappings = MappedExternalIdsByDisplayName.Find(QueryOptions.AuthType);
		if (Mappings)
		{
			for (const FString& ExternalId : ExternalIds)
			{
				const TSharedRef<const FUniqueNetId>* UserId = Mappings->Find(ExternalId);
				if (UserId)
				{
					OutIds.Add(*UserId);
				}
				else
				{
					OutIds.Add(nullptr);
				}
			}
		}
	}
	else
	{
		const FExternalIdToUserIdMapping* Mappings = MappedExternalIdsById.Find(QueryOptions.AuthType);
		if (Mappings)
		{
			for (const FString& ExternalId : ExternalIds)
			{
				const TSharedRef<const FUniqueNetId>* UserId = Mappings->Find(ExternalId);
				if (UserId)
				{
					OutIds.Add(*UserId);
				}
				else
				{
					OutIds.Add(nullptr);
				}
			}
		}
	}
}

bool FOnlineAccountMappingMcp::QueryExternalIdMappings(const FUniqueNetId& UserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const IOnlineUser::FOnQueryExternalIdMappingsComplete& Delegate)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}
	else if (ExternalIds.Num() == 0)
	{
		ErrorStr = TEXT("No external ids to query for");
	}
	else
	{
		const int32 RequestIndex = ExternalIdMappingsRequests.Add(FPendingExternalIdMappings(FPendingExternalIdMappings::NextRequestIdentifier++, UserId, QueryOptions, ExternalIds, Delegate));
		FPendingExternalIdMappings& RequestRef = ExternalIdMappingsRequests[RequestIndex];

		// Split request into batches of up to 100 external ids per request - API has a limit of 100 ids per call
		constexpr int32 BatchSize = 100;
		for (int32 StartIndex = 0; StartIndex < ExternalIds.Num(); StartIndex += BatchSize)
		{
			TArray<FString> RequestExternalIds;

			const int32 EndIndex = FMath::Min(StartIndex + BatchSize, ExternalIds.Num());
			for (int32 Index = StartIndex; Index < EndIndex; ++Index)
			{
				RequestExternalIds.Add(ExternalIds[Index]);
			}

			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccountMappingMcp::QueryExternalIdMappings_HttpRequestComplete, RequestRef.RequestIdentifier);
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("POST"));

			if (QueryOptions.bLookupByDisplayName)
			{
				HttpRequest->SetURL(GetBaseUrl() + QueryExternalIdMappingsByDisplayNameUrl);
				HttpRequest->SetContentAsString(FQueryExternalDisplayNameMappingsRequest(QueryOptions.AuthType, RequestExternalIds).ToJson());
			}
			else
			{
				HttpRequest->SetURL(GetBaseUrl() + QueryExternalIdMappingsByIdUrl);
				HttpRequest->SetContentAsString(FQueryExternalIdMappingsRequest(QueryOptions.AuthType, RequestExternalIds).ToJson());
			}

			UE_LOG_ONLINE(Verbose, TEXT("Starting QueryExternalIdMappings request."));
			if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
			{
				RequestRef.HttpRequests.Add(HttpRequest);
			}
			else
			{
				ErrorStr = TEXT("Failed to process http request");
			}
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryExternalIdMappings request failed. %s"), *ErrorStr);
		Delegate.ExecuteIfBound(false, UserId, QueryOptions, ExternalIds, ErrorStr);
		return false;
	}

	return true;
}

bool FOnlineAccountMappingMcp::QueryUserIdFromDisplayName(const FUniqueNetId& RequestingUserId, const FString& DisplayName)
{
	FString ErrorStr;
	if (!RequestingUserId.IsValid())
	{
		ErrorStr = TEXT("Invalid requesting userid");
	}
	else if (DisplayName.IsEmpty())
	{
		ErrorStr = TEXT("Empty identification string request");
	}
	else
	{
		for (const auto& Request : DisplayNameMappingRequests)
		{
			if (Request.Value.RequestingUserId == FUniqueNetIdString(RequestingUserId))
			{
				ErrorStr = FString::Printf(TEXT("Already pending for user=%s"), *RequestingUserId.ToDebugString());
				break;
			}
		}
	}

	if (ErrorStr.IsEmpty())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		DisplayNameMappingRequests.Add(HttpRequest, FPendingDisplayNameMapping(RequestingUserId, DisplayName));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccountMappingMcp::QueryUserIdFromDisplayName_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + QueryDisplayNameUrl.Replace(TEXT("`name"), *DisplayName));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("text/plain"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting QueryUserIdFromDisplayName request."));

		if (McpSubsystem->ProcessRequest(*this, RequestingUserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			DisplayNameMappingRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryUserIdFromDisplayName request failed. %s"), *ErrorStr);
	TriggerOnQueryUserIdFromDisplayNameCompleteDelegates(false, RequestingUserId, DisplayName, FUniqueNetIdString(), ErrorStr);
	return false;
}

void FOnlineAccountMappingMcp::AddExternalAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineAccountMapping.AddExternalAccount"));

	const FPendingAccountMapping& PendingAccountMapping = AccountMappingRequests.FindRef(HttpRequest);
	AccountMappingRequests.Remove(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;

	if (PendingAccountMapping.UserId.UniqueNetIdStr.IsEmpty())
	{
		ErrorStr = TEXT("No pending Http request found.");
	}
	else if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("AddExternalAccountMapping request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		ExternalAccountMappings.FindOrAdd(PendingAccountMapping.UserId.UniqueNetIdStr).AddUnique(PendingAccountMapping.ExternalAccount);
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("AddExternalAccount request failed. %s"), *ErrorStr);
	}

	TriggerOnAddExternalAccountCompleteDelegates(!ErrorStr.IsEmpty(), PendingAccountMapping.UserId, PendingAccountMapping.ExternalAccount, ErrorStr);
}

void FOnlineAccountMappingMcp::RemoveExternalAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineAccountMapping.RemoveExternalAccount"));

	const FPendingAccountMapping& PendingAccountMapping = AccountMappingRequests.FindRef(HttpRequest);
	AccountMappingRequests.Remove(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;

	if (PendingAccountMapping.UserId.UniqueNetIdStr.IsEmpty())
	{
		ErrorStr = TEXT("No pending Http request found.");
	}
	else if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("RemoveExternalAccount request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		ExternalAccountMappings.FindOrAdd(PendingAccountMapping.UserId.UniqueNetIdStr).Remove(PendingAccountMapping.ExternalAccount);
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RemoveExternalAccount request failed. %s"), *ErrorStr);
	}

	TriggerOnRemoveExternalAccountCompleteDelegates(!ErrorStr.IsEmpty(), PendingAccountMapping.UserId, PendingAccountMapping.ExternalAccount, ErrorStr);
}

void FOnlineAccountMappingMcp::QueryExternalIdMappings_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, int32 RequestIdentifier)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineAccountMapping.QueryExternalIdMappings"));

	int32 Index = ExternalIdMappingsRequests.IndexOfByPredicate([RequestIdentifier](const FPendingExternalIdMappings& PendingRequest)
	{
		return PendingRequest.RequestIdentifier == RequestIdentifier;
	});


	FString ErrorStr;
	FMcpQueryResult McpResult;

	ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult);

	// Do nothing if we can't find the request
	if (Index == INDEX_NONE) return;

	FPendingExternalIdMappings& PendingExternalIdMappings = ExternalIdMappingsRequests[Index];
	ensure(PendingExternalIdMappings.HttpRequests.Remove(HttpRequest) > 0);

	if (McpResult.bSucceeded)
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryExternalIdMappings request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		if (ResponseStr.IsEmpty())
		{
			ErrorStr = TEXT("Empty response payload");
		}
		else
		{
			FString ResponseStrJson = TEXT("{\"mcpAccountInfos\":") + ResponseStr + TEXT("}");
			TSharedPtr<FJsonObject> JsonObject;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStrJson);
			if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
			{
				TSharedPtr<FJsonObject> ObjectField = JsonObject->GetObjectField(TEXT("mcpAccountInfos"));

				// check(PendingExternalIdMappings.QueryOptions.bLookupByDisplayName);

				if (PendingExternalIdMappings.QueryOptions.bLookupByDisplayName)
				{
					FExternalDisplayNameToUserIdMapping& Mappings = MappedExternalIdsByDisplayName.FindOrAdd(PendingExternalIdMappings.QueryOptions.AuthType);
					for (auto AccountInfoIt = ObjectField->Values.CreateConstIterator(); AccountInfoIt; ++AccountInfoIt)
					{
						TSharedPtr<FJsonObject> ValueAsObject = AccountInfoIt->Value->AsObject();
						if (ValueAsObject.IsValid())
						{
							FString AccountId;
							if (ValueAsObject->TryGetStringField(TEXT("accountId"), AccountId) && !AccountId.IsEmpty())
							{
								TArray<TSharedRef<const FUniqueNetId>> ExistingEntries;
								Mappings.MultiFind(AccountInfoIt.Key(), ExistingEntries);

								// Only add if we don't already have this mapping
								if (!ExistingEntries.FindByPredicate([AccountId](const TSharedRef<const FUniqueNetId>& ExistingEntry) { return ExistingEntry->ToString() == AccountId; }))
								{
									Mappings.Add(AccountInfoIt.Key(), MakeShared<FUniqueNetIdString>(AccountId));
								}
							}
						}
					}
				}
				else
				{
					FExternalIdToUserIdMapping& Mappings = MappedExternalIdsById.FindOrAdd(PendingExternalIdMappings.QueryOptions.AuthType);
					for (auto AccountInfoIt = ObjectField->Values.CreateConstIterator(); AccountInfoIt; ++AccountInfoIt)
					{
						TSharedPtr<FJsonObject> ValueAsObject = AccountInfoIt->Value->AsObject();
						if (ValueAsObject.IsValid())
						{
							FString AccountId;
							if (ValueAsObject->TryGetStringField(TEXT("accountId"), AccountId) && !AccountId.IsEmpty())
							{
								// Add or update the mapping
								Mappings.Add(AccountInfoIt.Key(), MakeShared<FUniqueNetIdString>(AccountId));
							}
						}
					}
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryExternalIdMappings request failed. %s"), *ErrorStr);
	}

	if (PendingExternalIdMappings.HttpRequests.Num() == 0)
	{
		PendingExternalIdMappings.Delegate.ExecuteIfBound(ErrorStr.IsEmpty(), PendingExternalIdMappings.UserId, PendingExternalIdMappings.QueryOptions, PendingExternalIdMappings.ExternalIds, ErrorStr);
		ExternalIdMappingsRequests.RemoveAt(Index);
	}
}

void FOnlineAccountMappingMcp::QueryExternalAccounts_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineAccountMapping.QueryExternalAccounts"));

	const FPendingAccountMapping& PendingAccountMapping = AccountMappingRequests.FindRef(HttpRequest);
	AccountMappingRequests.Remove(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;

	if (PendingAccountMapping.UserId.UniqueNetIdStr.IsEmpty())
	{
		ErrorStr = TEXT("No pending Http request found.");
	}
	else if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryExternalAccountMappings request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		FString ResponseStrJson = TEXT("{\"mcpAccountInfos\":") + ResponseStr + TEXT("}");
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
		{
			TArray<TSharedPtr<FJsonValue>> JsonMcpAccounts = JsonObject->GetArrayField(TEXT("mcpAccountInfos"));

			for (auto MappingIt = JsonMcpAccounts.CreateConstIterator(); MappingIt; ++MappingIt)
			{
				TSharedPtr<FJsonObject> JsonMcpAccount = (*MappingIt)->AsObject();
				if (JsonMcpAccount.IsValid())
				{
					FString UserId = JsonMcpAccount->GetStringField(TEXT("epicId"));
					if (!UserId.IsEmpty())
					{
						TArray<FExternalOnlineAccount>& UserMappings = ExternalAccountMappings.FindOrAdd(UserId);
						UserMappings.Empty();

						TArray<TSharedPtr<FJsonValue>> JsonExternalAccounts = JsonMcpAccount->GetArrayField(TEXT("externalAccounts"));

						for (auto JsonExternalAccountIt = JsonExternalAccounts.CreateConstIterator(); JsonExternalAccountIt; ++JsonExternalAccountIt)
						{
							TSharedPtr<FJsonObject> JsonExternalAccountEntry = (*JsonExternalAccountIt)->AsObject();
							if (JsonExternalAccountEntry.IsValid())
							{
								FExternalOnlineAccount ExternalAccount(
									JsonExternalAccountEntry->GetStringField(TEXT("type")),
									JsonExternalAccountEntry->GetStringField(TEXT("externalId"))
								);
								if (!ExternalAccount.Type.IsEmpty() && !ExternalAccount.Id.IsEmpty())
								{
									UserMappings.Add(ExternalAccount);
								}
							}
						}
					}
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryExternalAccountMappings request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryExternalAccountsCompleteDelegates(!ErrorStr.IsEmpty(), PendingAccountMapping.UserId, ErrorStr);
}

void FOnlineAccountMappingMcp::QueryUserIdFromDisplayName_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineAccountMapping.QueryUserIdFromDisplayName"));

	const FPendingDisplayNameMapping& PendingDisplayNameMapping = DisplayNameMappingRequests.FindRef(HttpRequest);
	DisplayNameMappingRequests.Remove(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	FUniqueNetIdString IdentifiedGameAccountId;
	if (PendingDisplayNameMapping.RequestingUserId.UniqueNetIdStr.IsEmpty())
	{
		ErrorStr = TEXT("No pending Http request found.");
	}
	else if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryUserIdFromDisplayName request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		if (ResponseStr.IsEmpty())
		{
			ErrorStr = TEXT("Empty response payload");
		}
		else
		{
			TSharedPtr<FJsonObject> JsonUser;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStr);
			if (FJsonSerializer::Deserialize(JsonReader, JsonUser) && JsonUser.IsValid())
			{
				FString EpicId = "";
				if (JsonUser->TryGetStringField(TEXT("epicId"), EpicId))
				{
					IdentifiedGameAccountId = FUniqueNetIdString(EpicId);
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Invalid user id in payload=%s"), *ResponseStr);
				}
			}
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryUserIdFromDisplayName request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryUserIdFromDisplayNameCompleteDelegates(!ErrorStr.IsEmpty(), PendingDisplayNameMapping.RequestingUserId, PendingDisplayNameMapping.DisplayName, IdentifiedGameAccountId, ErrorStr);
}
