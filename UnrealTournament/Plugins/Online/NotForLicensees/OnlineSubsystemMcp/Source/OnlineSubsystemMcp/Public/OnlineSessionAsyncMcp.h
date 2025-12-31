#pragma once

class FOnlineAsyncTaskMcpSessionBased : public FOnlineAsyncTaskBasic<FOnlineSubsystemMcp>
{
public:
	FOnlineAsyncTaskMcpSessionBased(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false)
		: FOnlineAsyncTaskBasic(InSubsystem)
	{
		SessionName = NamedSession->SessionName;
		SessionIdStr = NamedSession->SessionInfo.IsValid() ? NamedSession->SessionInfo->GetSessionId().ToString() : TEXT("INVALID");
		HostingPlayerNum = NamedSession->HostingPlayerNum;
		bOwnsSession = bInOwnsSession;
		bUpdatesSession = bInUpdatesSession;
		ConnectionStatus = EOnlineServerConnectionStatus::Normal;

		if (bInUpdatesSession)
		{
			NamedSession->SetUpdating(true);
		}
	}

	virtual void Finalize() override;
	virtual void TriggerDelegates() override;

protected:
	bool ProcessConnectionStatus(const FHttpRequestPtr HttpRequest, const FHttpResponsePtr HttpResponse, bool bSucceeded, FString& ErrorStr);

	virtual EOnlineServerConnectionStatus::Type HandleBadRequest(const FMcpQueryResult& Result);

protected:
	FName SessionName;
	FString SessionIdStr;
	int32 HostingPlayerNum;
	bool bOwnsSession;
	bool bUpdatesSession;
	EOnlineServerConnectionStatus::Type ConnectionStatus;
};

class FOnlineAsyncTaskMcpCreateSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpCreateSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void CreateInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

public:
	FString JsonRequestStr;
	TSharedPtr<FJsonObject> JsonObject;
};

class FOnlineAsyncTaskMcpDestroySession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpDestroySession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false, FOnDestroySessionCompleteDelegate InCompletionDelegate = FOnDestroySessionCompleteDelegate())
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
		CompletionDelegate = InCompletionDelegate;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void DestroyInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	FOnDestroySessionCompleteDelegate CompletionDelegate;
};

class FOnlineAsyncTaskMcpEndSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpEndSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void EndInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
};

class FOnlineAsyncTaskMcpFindFriendSession : public FOnlineAsyncTaskBasic<FOnlineSubsystemMcp>
{
public:
	FOnlineAsyncTaskMcpFindFriendSession(FOnlineSubsystemMcp* InSubsystem, int32 InSearchingPlayerNum, const FUniqueNetIdString& InFriendId, const TSharedPtr<FOnlineSessionSearch>& InSearchSettings)
		: FOnlineAsyncTaskBasic(InSubsystem)
	{
		SearchingPlayerNum = InSearchingPlayerNum;
		FriendId = InFriendId;
		SearchSettings = InSearchSettings;
		BestSessionIdx = INDEX_NONE;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void FindFriendSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	int32 SearchingPlayerNum;
	FUniqueNetIdString FriendId;
	TSharedPtr<FOnlineSessionSearch> SearchSettings;
	TArray<TSharedPtr<FJsonValue>> SearchResults;
	int32 BestSessionIdx;
};

class FOnlineAsyncTaskMcpFindSession : public FOnlineAsyncTaskBasic<FOnlineSubsystemMcp>
{
public:
	FOnlineAsyncTaskMcpFindSession(FOnlineSubsystemMcp* InSubsystem, int32 InSearchingPlayerNum, const FString& InJsonRequestStr, int32 InPlatformHash, const TSharedPtr<FOnlineSessionSearch>& InSearchSettings)
		: FOnlineAsyncTaskBasic(InSubsystem)
	{
		SearchingPlayerNum = InSearchingPlayerNum;
		JsonRequestStr = InJsonRequestStr;
		PlatformHash = InPlatformHash;
		SearchSettings = InSearchSettings;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void FindInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	int32 SearchingPlayerNum;
	FString JsonRequestStr;
	int32 PlatformHash;
	TSharedPtr<FOnlineSessionSearch> SearchSettings;
	TArray<TSharedPtr<FJsonValue>> SearchResults;
};

class FOnlineAsyncTaskMcpFindSingleSession : public FOnlineAsyncTaskBasic<FOnlineSubsystemMcp>
{
public:
	FOnlineAsyncTaskMcpFindSingleSession(FOnlineSubsystemMcp* InSubsystem, int32 InSearchingUserNum, const FUniqueNetIdString& InSearchingUser, const FUniqueNetIdString& InSessionId, const FUniqueNetIdString& InFriendId, const TSharedPtr<FOnlineSessionSearch>& InSearchSettings, const FOnSingleSessionResultCompleteDelegate& InCompletionDelegate)
		: FOnlineAsyncTaskBasic(InSubsystem)
	{
		SearchingUserNum = InSearchingUserNum;
		SearchingUser = InSearchingUser;
		SessionId = InSessionId;
		FriendId = InFriendId;
		SearchSettings = InSearchSettings;
		CompletionDelegate = InCompletionDelegate;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void FindSingleSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	int32 SearchingUserNum;
	FUniqueNetIdString SearchingUser;
	FUniqueNetIdString SessionId;
	FUniqueNetIdString FriendId;
	TSharedPtr<FOnlineSessionSearch> SearchSettings;
	TSharedPtr<FJsonObject> SearchResult;
	FOnSingleSessionResultCompleteDelegate CompletionDelegate;
};

class FOnlineAsyncTaskMcpInviteToSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpInviteToSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, const FString& InFromUserId, const TArray<FString>& InInvitees)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession)
	{
		FromUserId = InFromUserId;
		Invitees = InInvitees;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void InviteToSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	FString FromUserId;
	FJsonSerializableArray Invitees;
};

class FOnlineAsyncTaskMcpJoinSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpJoinSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, const FString& InAccountId)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession)
	{
		AccountId = InAccountId;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void JoinInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	FString AccountId;
};

class FOnlineAsyncTaskMcpStartSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpStartSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void StartInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
};

class FOnlineAsyncTaskMcpUpdateSession : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpUpdateSession(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false, const FString& InJsonRequestStr = TEXT(""))
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
		JsonRequestStr = InJsonRequestStr;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void UpdateInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	FString JsonRequestStr;
	TSharedPtr<FJsonObject> JsonObject;
};

class FOnlineAsyncTaskMcpUpdateSessionHeartbeat : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpUpdateSessionHeartbeat(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, bool bInOwnsSession = false, bool bInUpdatesSession = false)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, bInUpdatesSession)
	{
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void Initialize() override;

private:
	void UpdateInternetSessionHeartbeat_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
};

class FOnlineAsyncTaskMcpRegisterPlayers : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpRegisterPlayers(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, const TArray<TSharedRef<const FUniqueNetId>>& InPlayersList, bool bInWasInvited, bool bInOwnsSession)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, true)
	{
		PlayersList = InPlayersList;
		bWasInvited = bInWasInvited;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

protected:
	virtual EOnlineServerConnectionStatus::Type HandleBadRequest(const FMcpQueryResult& Result) override;
	void RegisterPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	TArray<TSharedRef<const FUniqueNetId>> PlayersList;
	TSharedPtr<FJsonObject> JsonObject;
	bool bWasInvited;
};

class FOnlineAsyncTaskMcpUnregisterPlayers : public FOnlineAsyncTaskMcpSessionBased
{
public:
	FOnlineAsyncTaskMcpUnregisterPlayers(FOnlineSubsystemMcp* InSubsystem, FNamedOnlineSessionMcp* NamedSession, const TArray<TSharedRef<const FUniqueNetId>>& InPlayersList, bool bInOwnsSession)
		: FOnlineAsyncTaskMcpSessionBased(InSubsystem, NamedSession, bInOwnsSession, true)
	{
		PlayersList = InPlayersList;
	}

	virtual FString ToString() const override;
	virtual void Finalize() override;
	virtual void TriggerDelegates() override;
	virtual void Initialize() override;

private:
	void UnregisterPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

protected:
	TArray<TSharedRef<const FUniqueNetId>> PlayersList;
	TSharedPtr<FJsonObject> JsonObject;
};
