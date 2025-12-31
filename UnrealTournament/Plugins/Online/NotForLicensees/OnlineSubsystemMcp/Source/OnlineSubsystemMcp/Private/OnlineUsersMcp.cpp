#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineUsersMcp.h"

TSharedRef<const FUniqueNetId> FOnlineUserInfoMcp::GetUserId() const
{
	return UserId;
}

FString FOnlineUserInfoMcp::GetRealName() const
{
	const FString* FoundValue = AccountData.Find(TEXT("name"));
	if (FoundValue)
	{
		return *FoundValue;
	}
	return FString();
}

FString FOnlineUserInfoMcp::GetDisplayName(const FString& Platform) const
{
	if (Platform.IsEmpty())
	{
		const FString* FoundValue = AccountData.Find(TEXT("displayName"));
		if (FoundValue)
		{
			return *FoundValue;
		}
	}
	else
	{
		const FString* FoundValue = AccountData.Find(FString::Printf(TEXT("%s:displayname"), *Platform.ToLower()));
		if (FoundValue)
		{
			return *FoundValue;
		}
	}
	return FString();
}

bool FOnlineUserInfoMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return GetAccountData(AttrName, OutAttrValue);
}

bool FOnlineUserInfoMcp::GetAccountData(const FString& Key, FString& OutVal) const
{
	const FString* FoundValue = AccountData.Find(Key);
	if (FoundValue)
	{
		OutVal = *FoundValue;
		return true;
	}
	return false;
}

FOnlineUsersMcp::FOnlineUsersMcp(FOnlineSubsystemMcp* InSubsystem)
	: FAccountServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineUsersMcp")),
	  QueryUserAccountsUrl(TEXT("/api/public/account"))
{
	GConfig->GetString(*IniSectionName, TEXT("QueryUserAccountsUrl"), QueryUserAccountsUrl, GEngineIni);
}

bool FOnlineUsersMcp::QueryUserInfo(int32 LocalUserNum, const TArray<TSharedRef<const FUniqueNetId>>& UserIds)
{
	FString ErrorStr;
	if (UserIds.Num() == 0)
	{
		ErrorStr = TEXT("No users specified");
	}
	else
	{
		TSharedPtr<const FUniqueNetId> LocalUserId;
		if (ValidateRequest(LocalUserNum, LocalUserId, ErrorStr) && LocalUserId.IsValid())
		{
			TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			PendingRequests.Add(HttpRequest, {LocalUserNum, UserIds});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUsersMcp::QueryUserInfo_HttpRequestComplete);
			FString Url = GetBaseUrl() + QueryUserAccountsUrl;
			bool bFirst = true;
			for (const TSharedRef<const FUniqueNetId>& UserId : UserIds)
			{
				if (bFirst)
				{
					bFirst = false;
					Url += FString::Printf(TEXT("?accountId=%s"), *UserId->ToString());
				}
				else
				{
					Url += FString::Printf(TEXT("&accountId=%s"), *UserId->ToString());
				}
			}
			HttpRequest->SetURL(Url);
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("GET"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting QueryUserInfo request."));

			if (McpSubsystem->ProcessRequest(*this, *LocalUserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				PendingRequests.Remove(HttpRequest);
			}
		}
	}

	if (!ErrorStr.IsEmpty()) UE_LOG_ONLINE(Verbose, TEXT("QueryUserInfo request failed. %s"), *ErrorStr);
	TriggerOnQueryUserInfoCompleteDelegates(LocalUserNum, false, UserIds, ErrorStr);
	return false;
}

bool FOnlineUsersMcp::GetAllUserInfo(int32 LocalUserNum, TArray<TSharedRef<class FOnlineUser>>& OutUsers)
{
	TSharedPtr<const FUniqueNetId> LocalUserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!LocalUserId.IsValid()) return false;

	TArray<FOnlineUserInfoMcpRef>* UserInfos = UsersMap.Find(LocalUserId->ToString());
	if (UserInfos)
	{
		for (const FOnlineUserInfoMcpRef& UserInfo : *UserInfos)
		{
			OutUsers.Add(UserInfo);
		}
		return true;
	}
	return false;
}

TSharedPtr<FOnlineUser> FOnlineUsersMcp::GetUserInfo(int32 LocalUserNum, const FUniqueNetId& UserId)
{
	TSharedPtr<const FUniqueNetId> LocalUserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!LocalUserId.IsValid()) return nullptr;

	TArray<FOnlineUserInfoMcpRef>* UserInfos = UsersMap.Find(LocalUserId->ToString());
	if (UserInfos)
	{
		for (const FOnlineUserInfoMcpRef& UserInfo : *UserInfos)
		{
			if (*UserInfo->GetUserId() == UserId)
			{
				return UserInfo;
			}
		}
	}
	return nullptr;
}

bool FOnlineUsersMcp::QueryUserIdMapping(const FUniqueNetId& UserId, const FString& DisplayNameOrEmail, const FOnQueryUserMappingComplete& Delegate)
{
	return McpSubsystem->GetMcpPersonaService()->QueryUserIdMapping(UserId, DisplayNameOrEmail, Delegate);
}

bool FOnlineUsersMcp::QueryExternalIdMappings(const FUniqueNetId& UserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const FOnQueryExternalIdMappingsComplete& Delegate)
{
	return McpSubsystem->GetMcpAccountMappingService()->QueryExternalIdMappings(UserId, QueryOptions, ExternalIds, Delegate);
}

void FOnlineUsersMcp::GetExternalIdMappings(const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, TArray<TSharedPtr<const FUniqueNetId>>& OutIds)
{
	McpSubsystem->GetMcpAccountMappingService()->GetExternalIdMappings(QueryOptions, ExternalIds, OutIds);
}

TSharedPtr<const FUniqueNetId> FOnlineUsersMcp::GetExternalIdMapping(const FExternalIdQueryOptions& QueryOptions, const FString& ExternalId)
{
	return McpSubsystem->GetMcpAccountMappingService()->GetExternalIdMapping(QueryOptions, ExternalId);
}

void FOnlineUsersMcp::QueryUserInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineUsersMcp_QueryUserInfo_HttpRequestComplete);
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUsers.QueryUserInfo"));

	FPendingUserOp PendingOp = PendingRequests.FindAndRemoveChecked(HttpRequest);

	FString SanitizerExcludePlatform;
	IMessageSanitizerPtr MessageSanitizer = McpSubsystem->GetMessageSanitizer(PendingOp.LocalUserNum, SanitizerExcludePlatform);

	TArray<FString> SanitizingNames;
	FMcpQueryResult McpResult;
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineUsersMcp_QueryUserInfo_HttpRequestComplete_Parsing);

		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryUserInfo request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		FString ResponseStrJson = TEXT("{\"users\":") + ResponseStr + TEXT("}");

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStrJson);

		TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(PendingOp.LocalUserNum);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			TArray<TSharedPtr<FJsonValue>> JsonArray = JsonObject->GetArrayField(TEXT("users"));

			TArray<FOnlineUserInfoMcpRef>& UserInfos = UsersMap.FindOrAdd(UserId->ToString());

			for (auto UserArrayIt = JsonArray.CreateConstIterator(); UserArrayIt; ++UserArrayIt)
			{
				TSharedPtr<FJsonObject> JsonUser = (*UserArrayIt)->AsObject();
				if (!JsonUser.IsValid() || !JsonUser->HasField(TEXT("id")))
				{
					continue;
				}

				FString EpicId = JsonUser->GetStringField(TEXT("id"));
				TSharedRef<FOnlineUserInfoMcp> User = MakeShared<FOnlineUserInfoMcp>(EpicId);

				FUserPendingSanitizationInfo SanitizationInfo(User);

				for (auto Pair : JsonUser->Values)
				{
					if (Pair.Value->Type == EJson::String)
					{
						User->AccountData.Add(Pair.Key, Pair.Value->AsString());
					}
					else if (Pair.Value->Type == EJson::Object)
					{
						if (Pair.Key == TEXT("externalAuths"))
						{
							TSharedPtr<FJsonObject> ExternalAuthsObj = Pair.Value->AsObject();
							for (auto AuthIt = ExternalAuthsObj->Values.CreateConstIterator(); AuthIt; ++AuthIt)
							{
								TSharedPtr<FJsonObject> ExternalAuthInfoObj = AuthIt->Value->AsObject();
								FString AuthType = AuthIt->Key.ToLower();
								FString AuthId = ExternalAuthInfoObj->GetStringField(TEXT("externalAuthId"));
								FString DisplayName = ExternalAuthInfoObj->GetStringField(TEXT("externalDisplayName"));
								User->AccountData.Add(FString::Printf(TEXT("%s:id"), *AuthType), AuthId);
								User->AccountData.Add(FString::Printf(TEXT("%s:displayname"), *AuthType), DisplayName);

								if (!DisplayName.IsEmpty() && SanitizerExcludePlatform != AuthType)
								{
									SanitizationInfo.DisplayNames.Add(AuthType, DisplayName);
								}
							}
						}
					}
				}

				FString DisplayName = User->GetDisplayName();
				if (!DisplayName.IsEmpty() && MessageSanitizer.IsValid())
				{
					SanitizationInfo.DisplayNames.Add(TEXT(""), DisplayName);
				}

				for (auto DisplayNameIt = SanitizationInfo.DisplayNames.CreateConstIterator(); DisplayNameIt; ++DisplayNameIt)
				{
					SanitizingNames.AddUnique(DisplayNameIt->Value);
				}

				if (SanitizationInfo.DisplayNames.Num() > 0)
				{
					UsersPendingSanitization.Add(SanitizationInfo);
				}

				int32 UserIndex = UserInfos.IndexOfByPredicate<FOnlineUserInfoMcpMatcher>(User);
				if (UserIndex != INDEX_NONE)
				{
					UserInfos.RemoveAtSwap(UserIndex);
				}

				UserInfos.Add(User);
				RecentlyCompletedUserIds.Add(User->UserId);
			}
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
		UE_LOG_ONLINE(Warning, TEXT("QueryUserInfo request failed. %s"), *ErrorStr);
	}

	if (!SanitizingNames.Num() == 0)
	{
		QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineUsersMcp_QueryUserInfo_HttpRequestComplete_Sanitizing);
		auto MessageSanitizerCallback = FOnMessageArrayProcessed::CreateThreadSafeSP(this, &FOnlineUsersMcp::HandleSanitizedMessage, PendingOp.LocalUserNum, SanitizingNames);
		MessageSanitizer->SanitizeMessageArray(SanitizingNames, MessageSanitizerCallback);
	}

	if (UsersPendingSanitization.Num() == 0 && PendingRequests.Num() == 0)
	{
		QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineUsersMcp_QueryUserInfo_HttpRequestComplete_Delegates);
		TriggerOnQueryUserInfoCompleteDelegates(PendingOp.LocalUserNum, ErrorStr.IsEmpty(), RecentlyCompletedUserIds, ErrorStr);
		RecentlyCompletedUserIds.Empty();
	}
}

bool FOnlineUsersMcp::ValidateRequest(int32 LocalUserNum, TSharedPtr<const FUniqueNetId>& OutUserId, FString& OutErrorStr)
{
	OutErrorStr = TEXT("");
	if (LocalUserNum >= MAX_LOCAL_PLAYERS)
	{
		OutErrorStr = FString::Printf(TEXT("Invalid LocalUserNum=%d"), LocalUserNum);
		return false;
	}

	OutUserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!OutUserId.IsValid())
	{
		OutErrorStr = TEXT("Invalid userid");
		return false;
	}

	for (const TPair<FHttpRequestPtr, FPendingUserOp>& Pair : PendingRequests)
	{
		if (Pair.Value.LocalUserNum == LocalUserNum)
		{
			OutErrorStr = FString::Printf(TEXT("Already pending for LocalUserNum=%d"), LocalUserNum);
			return false;
		}
	}

	return true;
}

void FOnlineUsersMcp::HandleSanitizedMessage(bool bSuccess, const TArray<FString>& SanitizedMessages, int32 LocalUserNum, TArray<FString> SanitizingNames)
{
	QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineUsersMcp_HandleSanitizedMessage);
	ensure((bSuccess == false) || (SanitizedMessages.Num() == SanitizingNames.Num()));

	const TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (UserId.IsValid())
	{
		TArray<FOnlineUserInfoMcpRef>& UserInfos = UsersMap.FindOrAdd(UserId->ToString());
		if (UsersPendingSanitization.Num() > 0)
		{
			for (int32 PendingIndex = UsersPendingSanitization.Num() - 1; PendingIndex >= 0; --PendingIndex)
			{
				FUserPendingSanitizationInfo& PendingSanitization = UsersPendingSanitization[PendingIndex];
				for (auto DisplayNameIt = PendingSanitization.DisplayNames.CreateConstIterator(); DisplayNameIt; ++DisplayNameIt)
				{
					int32 NameIndex = SanitizingNames.IndexOfByKey(DisplayNameIt->Value);
					FOnlineUserInfoMcpRef* UserInfo = UserInfos.FindByPredicate<FOnlineUserInfoMcpMatcher>(PendingSanitization.User);
					if (UserInfo)
					{
						if (bSuccess)
						{
							if (DisplayNameIt->Key.IsEmpty())
							{
								(*UserInfo)->AccountData.Add(TEXT("displayName"), SanitizedMessages[NameIndex]);
							}
							else
							{
								(*UserInfo)->AccountData.Add(FString::Printf(TEXT("%s:displayname"), *DisplayNameIt->Key.ToLower()), SanitizedMessages[NameIndex]);
							}
						}
						else
						{
							UE_LOG_ONLINE(Warning, TEXT("HandleSanitizedMessage failed to sanitize name '%s' for user '%s'"), *DisplayNameIt->Value, *PendingSanitization.User->GetUserId()->ToString());
						}
					}
				}
				UsersPendingSanitization.RemoveAt(PendingIndex);
			}
		}
	}

	if (UsersPendingSanitization.Num() == 0)
	{
		QUICK_SCOPE_CYCLE_COUNTER(FOnlineUsersMcp_HandleSanitizedMessage_Delegates);
		TriggerOnQueryUserInfoCompleteDelegates(LocalUserNum, true, RecentlyCompletedUserIds, TEXT(""));
		RecentlyCompletedUserIds.Empty();
	}
}
