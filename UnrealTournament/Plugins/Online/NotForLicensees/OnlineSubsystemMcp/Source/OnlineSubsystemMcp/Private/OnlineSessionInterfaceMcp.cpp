#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSessionInterfaceMcp.h"

#include "NboSerializerMcp.h"
#include "Online.h"
#include "OnlineSessionAsyncMcp.h"
#include "OnlineSessionJsonMcp.h"
#include "SocketSubsystem.h"


// ----------------------------------------------------------------------------------------------------
// FNamedOnlineSessionMcp

double FNamedOnlineSessionMcp::HeartbeatInterval = 30.0;

FNamedOnlineSessionMcp::FNamedOnlineSessionMcp(FName InSessionName, const FOnlineSession& Session)
	: FNamedOnlineSession(InSessionName, Session),
	  bHeartbeatInProgress(0),
	  LastHeartbeat(FPlatformTime::Seconds() + FMath::RandRange(0.5f, 1.5f) * HeartbeatInterval),
	  NumPendingRemoveRegistrants(0) {}

FNamedOnlineSessionMcp::FNamedOnlineSessionMcp(FName InSessionName, const FOnlineSessionSettings& InSessionSettings)
	: FNamedOnlineSession(InSessionName, InSessionSettings),
	  bHeartbeatInProgress(0),
	  LastHeartbeat(FPlatformTime::Seconds() + FMath::RandRange(0.5f, 1.5f) * HeartbeatInterval),
	  NumPendingRemoveRegistrants(0) {}

// ----------------------------------------------------------------------------------------------------
// FGameInviteMcp

struct FGameInviteMcp
{
	bool Serialize(const TSharedPtr<FJsonObject>& JsonInviteMessage)
	{
		if (JsonInviteMessage->HasField(TEXT("fromId")) &&
			JsonInviteMessage->HasField(TEXT("sessionName")) &&
			JsonInviteMessage->HasField(TEXT("clientId")) &&
			JsonInviteMessage->HasField(TEXT("sessionSettings"))
		)
		{
			FromId = JsonInviteMessage->GetStringField(TEXT("fromId"));
			SessionName = JsonInviteMessage->GetStringField(TEXT("sessionName"));
			AppId = JsonInviteMessage->GetStringField(TEXT("clientId"));

			const TSharedRef<FOnlineSessionInfoMcp> SessionInfo = MakeShared<FOnlineSessionInfoMcp>();

			InviteSessionResult.PingInMs = 1;
			InviteSessionResult.Session.SessionInfo = SessionInfo;

			const TSharedPtr<FJsonObject> SessionInvite = JsonInviteMessage->GetObjectField(TEXT("sessionSettings"));
			ReadSession(NAME_None, SessionInvite.ToSharedRef(), &InviteSessionResult.Session, false);
		}

		return InviteSessionResult.IsValid();
	}

	bool IsValid() const
	{
		return !FromId.IsEmpty() && !SessionName.IsEmpty() && !AppId.IsEmpty() && InviteSessionResult.IsValid();
	}

	FString FromId;
	FString SessionName;
	FString AppId;
	FOnlineSessionSearchResult InviteSessionResult;
};

// ----------------------------------------------------------------------------------------------------
// FOnlineSessionInfoMcp

FOnlineSessionInfoMcp::FOnlineSessionInfoMcp()
	: HostAddr(NULL),
	  SessionId(NULL) {}

FOnlineSessionInfoMcp::FOnlineSessionInfoMcp(const TSharedPtr<const FUniqueNetIdString>& InSessionId)
	: HostAddr(NULL),
	  SessionId(InSessionId) {}

void FOnlineSessionInfoMcp::Init()
{
	// Empty
}

void FOnlineSessionInfoMcp::InitLAN()
{
	// Read the IP from the system
	bool bCanBindAll;
	HostAddr = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bCanBindAll);
	check(HostAddr.IsValid());

	const IOnlineSubsystem* MCP = IOnlineSubsystem::Get(MCP_SUBSYSTEM);
	const FOnlineSessionMcpPtr SessionInt = StaticCastSharedPtr<FOnlineSessionMcp>(MCP->GetSessionInterface());
	check(SessionInt.IsValid());

	// Now set the port that was configured
	HostAddr->SetPort(SessionInt->UrlConfig.DefaultPort);
	SessionId = MakeShared<FUniqueNetIdString>(FGuid::NewGuid().ToString());

	Init();
}

// ----------------------------------------------------------------------------------------------------
// FOnlineSessionMcp

FOnlineSessionMcp::FOnlineSessionMcp(FOnlineSubsystemMcp* InSubsystem)
	: FGameServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineSessionMcp")),
	  LastHeartbeatCheck(0),
	  LANSession(nullptr),
	  PendingInvite(),
	  CurrentSessionSearch(nullptr),
	  SessionSortWeight(0),
	  CreateSessionUrl(TEXT("/api/matchmaking/session")),
	  ExistingSessionUrl(TEXT("/api/matchmaking/session/`id")),
	  ExistingSessionHeartbeatUrl(TEXT("/api/matchmaking/session/`id/heartbeat")),
	  JoinSessionUrl(TEXT("/api/matchmaking/session/`id/join?accountId=`accountId")),
	  StartSessionUrl(TEXT("/api/matchmaking/session/`id/start")),
	  EndSessionUrl(TEXT("/api/matchmaking/session/`id/stop")),
	  InviteSessionUrl(TEXT("/api/matchmaking/session/`id/invite")),
	  RegisterPlayerUrl(TEXT("/api/matchmaking/session/`id/players")),
	  FindSessionsUrl(TEXT("/api/matchmaking/session/matchMakingRequest")),
	  FindPlayerUrl(TEXT("/api/matchmaking/session/findPlayer/`id")),
	  UrlConfig()
{
	GConfig->GetString(*IniSectionName, TEXT("CreateSessionUrl"), CreateSessionUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("ExistingSessionUrl"), ExistingSessionUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("ExistingSessionHeartbeatUrl"), ExistingSessionHeartbeatUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("RegisterPlayerUrl"), RegisterPlayerUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("FindSessionsUrl"), FindSessionsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("FindPlayerUrl"), FindPlayerUrl, GEngineIni);

	UrlConfig.Init();

	int SortWeight = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("SortWeight="), SortWeight))
		SessionSortWeight = SortWeight;

	CheckPendingSessionInvite();
}

void FOnlineSessionMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineSessionMcp::HandleXmppConnectionCreated"));

	if (Connection->Messages().IsValid())
	{
		OnXmppMessageReceivedDelegateHandle = Connection->Messages()->OnReceiveMessage().AddThreadSafeSP(this, &FOnlineSessionMcp::OnXmppMessageReceived);
	}
}

void FOnlineSessionMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineSessionMcp::HandleXmppConnectionRemoved"));

	if (Connection->Messages().IsValid())
	{
		Connection->Messages()->OnReceiveMessage().Remove(OnXmppMessageReceivedDelegateHandle);
	}
}

FString GenerateDedicatedServerName()
{
	FString HostName = TEXT("Unknown");
	if (!ISocketSubsystem::Get()->GetHostName(HostName))
	{
		// could not get hostname, use address
		bool bCanBindAll;
		const TSharedPtr<class FInternetAddr> Addr = ISocketSubsystem::Get()->GetLocalHostAddr(*GLog, bCanBindAll);
		Addr->SetPort(FMath::Rand() + RAND_MAX); // Random port between 32768 and 65535
		HostName = Addr->ToString(false);
	}
	return FString::Printf(TEXT("[DS]%s-%d"), *HostName, FPlatformProcess::GetCurrentProcessId());
}

bool FOnlineSessionMcp::CreateSession(int32 HostingPlayerNum, FName SessionName, const FOnlineSessionSettings& NewSessionSettings)
{
	uint32 Result = E_FAIL;

	// Check for an existing session
	FNamedOnlineSession* Session = GetNamedSession(SessionName);
	if (Session == NULL)
	{
		IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
		if (IdentityInt.IsValid() && IdentityInt->GetLoginStatus(HostingPlayerNum) != ELoginStatus::NotLoggedIn)
		{
			// Create a new session and deep copy the game settings
			Session = AddNamedSession(SessionName, NewSessionSettings);
			check(Session);
			Session->SessionState = EOnlineSessionState::Creating;

			if (McpSubsystem->IsDedicated())
			{
				static FString OwnerGuidStr = FGuid::NewGuid().ToString();
				static FString OwnerMachineName = GenerateDedicatedServerName();

				Session->OwningUserId = IdentityInt->CreateUniquePlayerId(OwnerGuidStr);
				Session->OwningUserName = OwnerMachineName;
				Session->SessionSettings.bIsDedicated = true;
			}
			else
			{
				Session->OwningUserId = IdentityInt->GetUniquePlayerId(HostingPlayerNum);
				Session->OwningUserName = IdentityInt->GetPlayerNickname(HostingPlayerNum);
			}

			if (Session->OwningUserId.IsValid())
			{
				Session->NumOpenPrivateConnections = NewSessionSettings.NumPrivateConnections;
				Session->NumOpenPublicConnections = NewSessionSettings.NumPublicConnections;
				Session->HostingPlayerNum = HostingPlayerNum;

				// Unique identifier of this build for compatibility
				Session->SessionSettings.BuildUniqueId = GetBuildUniqueId();

				// Create Internet or LAN match
				if (NewSessionSettings.bIsLANMatch)
				{
					Result = CreateLANSession(HostingPlayerNum, Session);
				}
				else
				{
					Result = CreateInternetSession(HostingPlayerNum, Session);
				}

				if (Result != ERROR_IO_PENDING)
				{
					// Set the game state as pending (not started)
					Session->SessionState = EOnlineSessionState::Pending;

					if (Result != ERROR_SUCCESS)
					{
						// Clean up the session info so we don't get into a confused state
						RemoveNamedSession(SessionName);
					}
					else
					{
						RegisterLocalPlayers(Session);
					}
				}
			}
			else
			{
				UE_LOG_ONLINE(Warning, TEXT("Cannot create session '%s': invalid user (%d)."), *SessionName.ToString(), HostingPlayerNum);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Cannot create session '%s': user not logged in (%d)."), *SessionName.ToString(), HostingPlayerNum);
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Cannot create session '%s': session already exists."), *SessionName.ToString());
	}

	if (Result != ERROR_IO_PENDING)
	{
		TriggerOnCreateSessionCompleteDelegates(SessionName, (Result == ERROR_SUCCESS) ? true : false);
	}

	return Result == ERROR_IO_PENDING || Result == ERROR_SUCCESS;
}

bool FOnlineSessionMcp::CreateSession(const FUniqueNetId& HostingPlayerId, FName SessionName, const FOnlineSessionSettings& NewSessionSettings)
{
	return CreateSession(GetLocalUserIdx(HostingPlayerId), SessionName, NewSessionSettings);
}

bool FOnlineSessionMcp::StartSession(FName SessionName)
{
	uint32 Result = E_FAIL;
	// Grab the session information by name
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)GetNamedSession(SessionName);
	if (Session)
	{
		// Can't start a match multiple times
		if (Session->SessionState == EOnlineSessionState::Pending ||
			Session->SessionState == EOnlineSessionState::Ended)
		{
			if (!Session->SessionSettings.bIsLANMatch)
			{
				Result = StartInternetSession(Session);
			}
			else
			{
				// If this lan match has join in progress disabled, shut down the beacon
				if (!Session->SessionSettings.bAllowJoinInProgress)
				{
					LANSession->StopLANSession();
				}
				Result = ERROR_SUCCESS;
				Session->SessionState = EOnlineSessionState::InProgress;
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Can't start an online session (%s) in state %s"),
			              *SessionName.ToString(),
			              EOnlineSessionState::ToString(Session->SessionState));
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Can't start an online game for session (%s) that hasn't been created"), *SessionName.ToString());
	}

	if (Result != ERROR_IO_PENDING)
	{
		// Just trigger the delegate
		TriggerOnStartSessionCompleteDelegates(SessionName, (Result == ERROR_SUCCESS) ? true : false);
	}

	return Result == ERROR_SUCCESS || Result == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::UpdateSession(FName SessionName, FOnlineSessionSettings& UpdatedSessionSettings, bool bShouldRefreshOnlineData)
{
	uint32 Result = E_FAIL;

	// Grab the session information by name
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)GetNamedSession(SessionName);
	if (Session)
	{
		if (!Session->SessionSettings.bIsLANMatch)
		{
			if (bShouldRefreshOnlineData)
			{
				FString JsonStr;
				const TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&JsonStr);
				WriteNamedSession(McpSubsystem->GetInstanceName(), JsonWriter, Session);
				JsonWriter->Close();

				FOnlineAsyncTaskMcpUpdateSession* NewTask = new FOnlineAsyncTaskMcpUpdateSession(McpSubsystem, Session, OwnsSession(Session), true, JsonStr);
				McpSubsystem->QueueAsyncTask(NewTask);
				Result = ERROR_IO_PENDING;
			}
			else
			{
				UE_LOG_ONLINE(Log, TEXT("UpdateInternetSession complete, skipping online refresh."));
				Result = ERROR_SUCCESS;
			}
		}
		else
		{
			Session->SessionSettings = UpdatedSessionSettings;
			Result = ERROR_SUCCESS;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("No session (%s) found for update!"), *SessionName.ToString());
	}
	if (Result != ERROR_IO_PENDING)
	{
		// Just trigger the delegate
		TriggerOnUpdateSessionCompleteDelegates(SessionName, (Result == ERROR_SUCCESS) ? true : false);
	}

	return Result == ERROR_SUCCESS || Result == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::EndSession(FName SessionName)
{
	uint32 Result = E_FAIL;

	// Grab the session information by name
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)GetNamedSession(SessionName);
	if (Session)
	{
		// Can't end a match that isn't in progress
		if (Session->SessionState == EOnlineSessionState::InProgress)
		{
			if (!Session->SessionSettings.bIsLANMatch)
			{
				Result = EndInternetSession(Session);
			}
			else
			{
				// If the session should be advertised and the lan beacon was destroyed, recreate
				if (Session->SessionSettings.bShouldAdvertise &&
					LANSession->LanBeacon == NULL &&
					McpSubsystem->IsServer())
				{
					// Recreate the beacon
					Result = CreateLANSession(Session->HostingPlayerNum, Session);
				}
				else
				{
					Result = ERROR_SUCCESS;
				}
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Can't end session (%s) in state %s"),
			              *SessionName.ToString(),
			              EOnlineSessionState::ToString(Session->SessionState));
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Can't end an online game for session (%s) that hasn't been created"),
		              *SessionName.ToString());
	}

	if (Result != ERROR_IO_PENDING)
	{
		if (Session)
		{
			Session->SessionState = EOnlineSessionState::Ended;
		}

		TriggerOnEndSessionCompleteDelegates(SessionName, (Result == ERROR_SUCCESS) ? true : false);
	}

	return Result == ERROR_SUCCESS || Result == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::DestroySession(FName SessionName, const FOnDestroySessionCompleteDelegate& CompletionDelegate)
{
	uint32 Result = E_FAIL;
	// Find the session in question
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)GetNamedSession(SessionName);
	if (Session)
	{
		if (Session->SessionState != EOnlineSessionState::Destroying)
		{
			if (!Session->SessionSettings.bIsLANMatch)
			{
				if (Session->SessionState == EOnlineSessionState::InProgress)
				{
					// Enqueue all the end session tasks first
					EndInternetSession(Session);
				}

				Result = DestroyInternetSession(Session, CompletionDelegate);
			}
			else
			{
				if (LANSession)
				{
					// Tear down the LAN beacon
					LANSession->StopLANSession();
					delete LANSession;
					LANSession = NULL;
				}

				Result = ERROR_SUCCESS;
			}

			if (Result != ERROR_IO_PENDING)
			{
				// The session info is no longer needed
				RemoveNamedSession(Session->SessionName);
				CompletionDelegate.ExecuteIfBound(SessionName, (Result == ERROR_SUCCESS) ? true : false);
				TriggerOnDestroySessionCompleteDelegates(SessionName, (Result == ERROR_SUCCESS) ? true : false);
			}
		}
		else
		{
			// Purposefully skip the delegate call as one should already be in flight
			UE_LOG_ONLINE(Warning, TEXT("Already in process of destroying session (%s)"), *SessionName.ToString());
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Can't destroy a null online session (%s)"), *SessionName.ToString());
		CompletionDelegate.ExecuteIfBound(SessionName, false);
		TriggerOnDestroySessionCompleteDelegates(SessionName, false);
	}

	return Result == ERROR_SUCCESS || Result == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::IsPlayerInSession(FName SessionName, const FUniqueNetId& UniqueId)
{
	return IsPlayerInSessionImpl(this, SessionName, UniqueId);
}

bool FOnlineSessionMcp::StartMatchmaking(const TArray<TSharedRef<const FUniqueNetId>>& LocalPlayers, FName SessionName, const FOnlineSessionSettings& NewSessionSettings, TSharedRef<FOnlineSessionSearch>& SearchSettings)
{
	UE_LOG(LogOnline, Warning, TEXT("StartMatchmaking is not supported on this platform. Use FindSessions of FindSessionById."));
	TriggerOnMatchmakingCompleteDelegates(SessionName, false);
	return false;
}

bool FOnlineSessionMcp::CancelMatchmaking(int32 SearchingPlayerNum, FName SessionName)
{
	UE_LOG(LogOnline, Warning, TEXT("CancelMatchmaking is not supported on this platform. Use CancelFindSessions."));
	TriggerOnCancelMatchmakingCompleteDelegates(SessionName, false);
	return false;
}

bool FOnlineSessionMcp::CancelMatchmaking(const FUniqueNetId& SearchingPlayerId, FName SessionName)
{
	UE_LOG(LogOnline, Warning, TEXT("CancelMatchmaking is not supported on this platform. Use CancelFindSessions."));
	TriggerOnCancelMatchmakingCompleteDelegates(SessionName, false);
	return false;
}

bool FOnlineSessionMcp::FindSessions(int32 SearchingPlayerNum, const TSharedRef<FOnlineSessionSearch>& SearchSettings)
{
	uint32 Return = E_FAIL;

	// Don't start another search while one is in progress
	if (!CurrentSessionSearch.IsValid() && SearchSettings->SearchState != EOnlineAsyncTaskState::InProgress)
	{
		// Free up previous results
		SearchSettings->SearchResults.Empty();

		// Copy the search pointer so we can keep it around
		CurrentSessionSearch = SearchSettings;

		// Check if its a LAN query
		if (SearchSettings->bIsLanQuery == false)
		{
			Return = FindInternetSession(SearchingPlayerNum, SearchSettings);
		}
		else
		{
			Return = FindLANSession();
		}

		if (Return == ERROR_IO_PENDING)
		{
			CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::InProgress;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Ignoring game search request while another search is pending"));
		Return = ERROR_IO_PENDING;
	}

	return Return == ERROR_SUCCESS || Return == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::FindSessions(const FUniqueNetId& SearchingPlayerId, const TSharedRef<FOnlineSessionSearch>& SearchSettings)
{
	return FindSessions(GetLocalUserIdx(SearchingPlayerId), SearchSettings);
}

bool FOnlineSessionMcp::FindSessionById(const FUniqueNetId& SearchingUserId, const FUniqueNetId& SessionId, const FUniqueNetId& FriendId, const FOnSingleSessionResultCompleteDelegate& CompletionDelegate)
{
	if (CurrentSessionSearch.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("Ignoring single search request while another search is pending"));
		FOnlineSessionSearchResult EmptyResult;
		CompletionDelegate.ExecuteIfBound(GetLocalUserIdx(SearchingUserId), false, EmptyResult);
		return false;
	}

	CurrentSessionSearch = MakeShareable(new FOnlineSessionSearch());
	CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::InProgress;

	FOnlineAsyncTaskMcpFindSingleSession* NewTask = new FOnlineAsyncTaskMcpFindSingleSession(McpSubsystem, GetLocalUserIdx(SearchingUserId), FUniqueNetIdString(SearchingUserId), FUniqueNetIdString(SessionId), FUniqueNetIdString(FriendId), CurrentSessionSearch, CompletionDelegate);
	McpSubsystem->QueueAsyncTask(NewTask);

	return true;
}

bool FOnlineSessionMcp::CancelFindSessions()
{
	uint32 Return = E_FAIL;
	if (CurrentSessionSearch.IsValid() && CurrentSessionSearch->SearchState == EOnlineAsyncTaskState::InProgress)
	{
		// Make sure it's the right type
		if (CurrentSessionSearch->bIsLanQuery)
		{
			check(LANSession);
			Return = ERROR_SUCCESS;
			LANSession->StopLANSession();
			CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::Failed;
			CurrentSessionSearch = nullptr;
		}
		else
		{
			Return = ERROR_SUCCESS;
			// There is no CANCEL lobby query
			CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::Failed;
			CurrentSessionSearch = nullptr;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Can't cancel a search that isn't in progress"));
	}

	if (Return != ERROR_IO_PENDING)
	{
		TriggerOnCancelFindSessionsCompleteDelegates(true);
	}

	return Return == ERROR_SUCCESS || Return == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::PingSearchResults(const FOnlineSessionSearchResult& SearchResult)
{
	return false;
}

bool FOnlineSessionMcp::JoinSession(int32 PlayerNum, FName SessionName, const FOnlineSessionSearchResult& DesiredSession)
{
	uint32 Return = E_FAIL;
	FNamedOnlineSession* Session = GetNamedSession(SessionName);
	// Don't join a session if already in one or hosting one
	if (Session == NULL)
	{
		// Create a named session from the search result data
		Session = AddNamedSession(SessionName, DesiredSession.Session);
		Session->HostingPlayerNum = PlayerNum;

		// Create Internet or LAN match
		if (!Session->SessionSettings.bIsLANMatch)
		{
			if (DesiredSession.Session.SessionInfo.IsValid())
			{
				const FOnlineSessionInfoMcp* SearchSessionInfo = (const FOnlineSessionInfoMcp*)DesiredSession.Session.SessionInfo.Get();

				FOnlineSessionInfoMcp* NewSessionInfo = new FOnlineSessionInfoMcp(SearchSessionInfo->SessionId);
				Session->SessionInfo = MakeShareable(NewSessionInfo);

				Return = JoinInternetSession(PlayerNum, Session, &DesiredSession.Session);
			}
			else
			{
				UE_LOG_ONLINE(Warning, TEXT("Invalid session info on search result"), *SessionName.ToString());
			}
		}
		else
		{
			FOnlineSessionInfoMcp* NewSessionInfo = new FOnlineSessionInfoMcp();
			Session->SessionInfo = MakeShareable(NewSessionInfo);

			Return = JoinLANSession(PlayerNum, Session, &DesiredSession.Session);
		}
		if (Return != ERROR_IO_PENDING)
		{
			if (Return != ERROR_SUCCESS)
			{
				// Clean up the session info so we don't get into a confused state
				RemoveNamedSession(SessionName);
			}
			else
			{
				RegisterLocalPlayers(Session);
			}
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Session (%s) already exists, can't join twice"), *SessionName.ToString());
	}

	if (Return != ERROR_IO_PENDING)
	{
		// Just trigger the delegate as having failed
		TriggerOnJoinSessionCompleteDelegates(SessionName, Return == ERROR_SUCCESS ? EOnJoinSessionCompleteResult::Success : EOnJoinSessionCompleteResult::UnknownError);
	}

	return Return == ERROR_SUCCESS || Return == ERROR_IO_PENDING;
}

bool FOnlineSessionMcp::JoinSession(const FUniqueNetId& LocalUserId, FName SessionName, const FOnlineSessionSearchResult& DesiredSession)
{
	return JoinSession(GetLocalUserIdx(LocalUserId), SessionName, DesiredSession);
}

bool FOnlineSessionMcp::FindFriendSession(int32 LocalUserNum, const FUniqueNetId& Friend)
{
	if (CurrentSessionSearch.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("Ignoring friend search request while another search is pending"));
		FOnlineSessionSearchResult EmptyResult;
		TriggerOnFindFriendSessionCompleteDelegates(LocalUserNum, false, EmptyResult);
		return false;
	}
	else
	{
		const TSharedRef<FOnlineSessionSearch> SearchSettings = MakeShareable(new FOnlineSessionSearch());
		SearchSettings->SearchState = EOnlineAsyncTaskState::InProgress;

		CurrentSessionSearch = SearchSettings;
		McpSubsystem->QueueAsyncTask(new FOnlineAsyncTaskMcpFindFriendSession(McpSubsystem, LocalUserNum, FUniqueNetIdString(Friend), CurrentSessionSearch));

		return true;
	}
}

bool FOnlineSessionMcp::FindFriendSession(const FUniqueNetId& LocalUserId, const FUniqueNetId& Friend)
{
	return FindFriendSession(GetLocalUserIdx(LocalUserId), Friend);
}

bool FOnlineSessionMcp::SendSessionInviteToFriend(int32 LocalUserNum, FName SessionName, const FUniqueNetId& Friend)
{
	TArray<TSharedRef<const FUniqueNetId>> Friends;
	Friends.Add(MakeShareable(new FUniqueNetIdString(Friend)));
	return SendSessionInviteToFriends(LocalUserNum, SessionName, Friends);
}

bool FOnlineSessionMcp::SendSessionInviteToFriend(const FUniqueNetId& LocalUserId, FName SessionName, const FUniqueNetId& Friend)
{
	return SendSessionInviteToFriend(GetLocalUserIdx(LocalUserId), SessionName, Friend);
}

bool FOnlineSessionMcp::SendSessionInviteToFriends(int32 LocalUserNum, FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Friends)
{
	FNamedOnlineSessionMcp* Session = static_cast<FNamedOnlineSessionMcp*>(GetNamedSession(SessionName));
	if (Session)
	{
		if (Session->SessionInfo.IsValid())
		{
			IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
			TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(LocalUserNum);

			TArray<FString> Invitees;
			for (int32 FriendIdx = 0; FriendIdx < Friends.Num(); FriendIdx++)
			{
				Invitees.Add(Friends[FriendIdx]->ToString());
			}

			McpSubsystem->QueueAsyncTask(new FOnlineAsyncTaskMcpInviteToSession(McpSubsystem, Session, UserId->ToString(), Invitees));
			return true;
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Invalid session info for invite %s"), *SessionName.ToString());
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Missing or invalid session %s for invite request"), *SessionName.ToString());
	}

	return false;
}

bool FOnlineSessionMcp::SendSessionInviteToFriends(const FUniqueNetId& LocalUserId, FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Friends)
{
	return SendSessionInviteToFriends(GetLocalUserIdx(LocalUserId), SessionName, Friends);
}

bool GetConnectStringFromSessionInfo(TSharedPtr<FOnlineSessionInfoMcp>& SessionInfo, FString& ConnectInfo, int32 PortOverride = 0)
{
	if (!SessionInfo.IsValid() || !SessionInfo->HostAddr.IsValid()) return false;

	if (PortOverride != 0)
	{
		ConnectInfo = FString::Printf(TEXT("%s:%d"), *SessionInfo->HostAddr->ToString(false), PortOverride);
	}
	else
	{
		ConnectInfo = FString::Printf(TEXT("%s"), *SessionInfo->HostAddr->ToString(true));
	}

	return true;
}

bool FOnlineSessionMcp::GetResolvedConnectString(FName SessionName, FString& ConnectInfo)
{
	FNamedOnlineSession* Session = GetNamedSession(SessionName);
	if (Session)
	{
		TSharedPtr<FOnlineSessionInfoMcp> SessionInfo = StaticCastSharedPtr<FOnlineSessionInfoMcp>(Session->SessionInfo);
		const bool bFound = GetConnectStringFromSessionInfo(SessionInfo, ConnectInfo);
		if (!bFound)
		{
			UE_LOG_ONLINE(Warning, TEXT("Invalid session info for session %s in GetResolvedConnectString()"), *SessionName.ToString());
		}
		return bFound;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unknown session name (%s) specified to GetResolvedConnectString()"), *SessionName.ToString());
		return false;
	}
}

bool FOnlineSessionMcp::GetResolvedConnectString(const FOnlineSessionSearchResult& SearchResult, FName PortType, FString& ConnectInfo)
{
	if (!SearchResult.Session.SessionInfo.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("Invalid session info in search result to GetResolvedConnectString()"));
		return false;
	}
	bool bSuccess = false;

	if (PortType == BeaconPort)
	{
		int BeaconListenPort = DEFAULT_BEACON_PORT;
		SearchResult.Session.SessionSettings.Get<int>(TEXT("BEACONPORT"), BeaconListenPort);

		TSharedPtr<FOnlineSessionInfoMcp> SessionInfo = StaticCastSharedPtr<FOnlineSessionInfoMcp>(SearchResult.Session.SessionInfo);
		bSuccess = GetConnectStringFromSessionInfo(SessionInfo, ConnectInfo, BeaconListenPort);
	}

	if (PortType == GamePort)
	{
		TSharedPtr<FOnlineSessionInfoMcp> SessionInfo = StaticCastSharedPtr<FOnlineSessionInfoMcp>(SearchResult.Session.SessionInfo);
		bSuccess = GetConnectStringFromSessionInfo(SessionInfo, ConnectInfo);
	}

	if (!bSuccess || ConnectInfo.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Invalid session info in search result to GetResolvedConnectString()"));
	}

	return bSuccess;
}

FOnlineSessionSettings* FOnlineSessionMcp::GetSessionSettings(FName SessionName)
{
	FNamedOnlineSession* Session = GetNamedSession(SessionName);
	return Session ? &Session->SessionSettings : nullptr;
}

bool FOnlineSessionMcp::RegisterPlayer(FName SessionName, const FUniqueNetId& PlayerId, bool bWasInvited)
{
	TArray<TSharedRef<const FUniqueNetId>> Players;
	Players.Add(MakeShareable(new FUniqueNetIdString(PlayerId)));
	return RegisterPlayers(SessionName, Players, bWasInvited);
}

bool FOnlineSessionMcp::RegisterPlayers(FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Players, bool bWasInvited)
{
	bool bSuccess = false;
	FNamedOnlineSessionMcp* Session = static_cast<FNamedOnlineSessionMcp*>(GetNamedSession(SessionName));
	if (Session)
	{
		if (Session->SessionInfo.IsValid())
		{
			FOnlineSessionInfoMcp* SessionInfo = static_cast<FOnlineSessionInfoMcp*>(Session->SessionInfo.Get());
			TArray<TSharedRef<const FUniqueNetId>> PlayersToRegister;

			for (int32 PlayerIdx = 0; PlayerIdx < Players.Num(); PlayerIdx++)
			{
				const TSharedRef<const FUniqueNetId>& PlayerId = Players[PlayerIdx];

				FUniqueNetIdMatcher PlayerMatch(*PlayerId);
				if (Session->RegisteredPlayers.IndexOfByPredicate(PlayerMatch) == INDEX_NONE)
				{
					++Session->NumPendingAddRegistrants;
					Session->RegisteredPlayers.Add(PlayerId);
					PlayersToRegister.Add(PlayerId);
				}
				else
				{
					UE_LOG_ONLINE(Log, TEXT("Player %s already registered in session %s"), *Players[PlayerIdx]->ToDebugString(), *SessionName.ToString());
				}
				RegisterVoice(*PlayerId);
			}

			if (PlayersToRegister.Num() > 0)
			{
				McpSubsystem->QueueAsyncTask(new FOnlineAsyncTaskMcpRegisterPlayers(McpSubsystem, Session, PlayersToRegister, bWasInvited, OwnsSession(Session)));
			}

			bSuccess = true;
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("No session info to join for session (%s)"), *SessionName.ToString());
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("No game present to join for session (%s)"), *SessionName.ToString());
	}

	TriggerOnRegisterPlayersCompleteDelegates(SessionName, Players, bSuccess);
	return bSuccess;
}

bool FOnlineSessionMcp::UnregisterPlayer(FName SessionName, const FUniqueNetId& PlayerId)
{
	TArray<TSharedRef<const FUniqueNetId>> Players;
	Players.Add(MakeShareable(new FUniqueNetIdString(PlayerId)));
	return UnregisterPlayers(SessionName, Players);
}

bool FOnlineSessionMcp::UnregisterPlayers(FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Players)
{
	bool bSuccess = false;

	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)GetNamedSession(SessionName);
	if (Session)
	{
		if (Session->SessionInfo.IsValid())
		{
			FOnlineSessionInfoMcp* SessionInfo = (FOnlineSessionInfoMcp*)(Session->SessionInfo.Get());

			TArray<TSharedRef<const FUniqueNetId>> PlayersToUnregister;
			for (int32 PlayerIdx = 0; PlayerIdx < Players.Num(); PlayerIdx++)
			{
				const TSharedRef<const FUniqueNetId>& PlayerId = Players[PlayerIdx];

				FUniqueNetIdMatcher PlayerMatch(*PlayerId);
				int32 RegistrantIndex = Session->RegisteredPlayers.IndexOfByPredicate(PlayerMatch);
				if (RegistrantIndex != INDEX_NONE)
				{
					++Session->NumPendingRemoveRegistrants;

					Session->RegisteredPlayers.RemoveAtSwap(RegistrantIndex);
					UnregisterVoice(*PlayerId);

					PlayersToUnregister.Add(PlayerId);
				}
				else
				{
					UE_LOG_ONLINE(Warning, TEXT("Player %s is not part of session (%s)"), *PlayerId->ToDebugString(), *SessionName.ToString());
				}
			}

			if (PlayersToUnregister.Num() > 0)
			{
				FOnlineAsyncTaskMcpUnregisterPlayers* NewTask = new FOnlineAsyncTaskMcpUnregisterPlayers(McpSubsystem, Session, PlayersToUnregister, OwnsSession(Session));
				McpSubsystem->QueueAsyncTask(NewTask);
			}

			bSuccess = true;
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("No session info to leave for session (%s)"), *SessionName.ToString());
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("No game present to leave for session (%s)"), *SessionName.ToString());
	}

	TriggerOnUnregisterPlayersCompleteDelegates(SessionName, Players, bSuccess);
	return bSuccess;
}

void FOnlineSessionMcp::ParseSearchResult(const TSharedRef<FJsonObject>& JsonObject) const
{
	FOnlineSessionSearchResult* Result = new(CurrentSessionSearch->SearchResults) FOnlineSessionSearchResult();

	FOnlineSessionInfoMcp* SessionInfo = new FOnlineSessionInfoMcp();
	SessionInfo->HostAddr = ISocketSubsystem::Get()->CreateInternetAddr();

	Result->Session.SessionInfo = MakeShareable(SessionInfo);
	Result->Session.SessionSettings = *CurrentSessionSearch->GetDefaultSessionSettings();

	ReadSession(McpSubsystem->GetInstanceName(), JsonObject, &Result->Session, false);

	const int32 LocalBuildId = GetBuildUniqueId();
	const int32 RemoteBuildId = Result->Session.SessionSettings.BuildUniqueId;

	if (RemoteBuildId == 0 || RemoteBuildId != LocalBuildId || !SessionInfo->IsValid())
	{
		const FString SessionId = SessionInfo->SessionId.IsValid() ? SessionInfo->SessionId->ToString() : TEXT("InvalidSessionId");

		if (!SessionInfo->SessionId.IsValid())
		{
			UE_LOG_ONLINE(Verbose, TEXT("Rejecting search result [%s]: invalid session id"), *SessionId);
		}

		if (!SessionInfo->HostAddr.IsValid())
		{
			UE_LOG_ONLINE(Verbose, TEXT("Rejecting search result [%s]: invalid host addr"), *SessionId);
		}

		if (RemoteBuildId == 0 || RemoteBuildId != LocalBuildId)
		{
			UE_LOG_ONLINE(Verbose, TEXT("Rejecting search result [%s]: invalid build id %d != %d"), *SessionId, LocalBuildId, RemoteBuildId);
		}

		if (Result->Session.SessionSettings.bUsesPresence)
		{
			UE_LOG_ONLINE(Verbose, TEXT("Rejecting search result [%s]: cant join presence session"), *SessionId);
		}

		CurrentSessionSearch->SearchResults.RemoveAtSwap(CurrentSessionSearch->SearchResults.Num() - 1);
	}
}

void FOnlineSessionMcp::RegisterLocalPlayers(FNamedOnlineSession* Session)
{
	if (McpSubsystem->IsDedicated()) return;

	const IOnlineIdentityPtr IdentityInt = McpSubsystem->GetMcpIdentityService();
	if (IdentityInt.IsValid())
	{
		TArray<TSharedRef<const FUniqueNetId>> PlayersToRegister;

		for (int LocalPlayerNum = 0; LocalPlayerNum < MAX_LOCAL_PLAYERS; ++LocalPlayerNum)
		{
			TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(0);
			if (UserId.IsValid())
			{
				PlayersToRegister.Add(UserId.ToSharedRef());
			}
		}
		RegisterPlayers(Session->SessionName, PlayersToRegister, false);
	}

	const IOnlineVoicePtr VoiceInt = McpSubsystem->GetVoiceInterface();
	if (VoiceInt.IsValid())
	{
		for (int LocalPlayerNum = 0; LocalPlayerNum < MAX_LOCAL_PLAYERS; ++LocalPlayerNum)
		{
			VoiceInt->RegisterLocalTalker(LocalPlayerNum);
		}
	}
}

void FOnlineSessionMcp::RegisterLocalPlayer(const FUniqueNetId& PlayerId, FName SessionName, const FOnRegisterLocalPlayerCompleteDelegate& Delegate)
{
	Delegate.ExecuteIfBound(PlayerId, EOnJoinSessionCompleteResult::Success);
}

void FOnlineSessionMcp::UnregisterLocalPlayer(const FUniqueNetId& PlayerId, FName SessionName, const FOnUnregisterLocalPlayerCompleteDelegate& Delegate)
{
	Delegate.ExecuteIfBound(PlayerId, true);
}

int32 FOnlineSessionMcp::GetNumSessions()
{
	FScopeLock ScopeLock(&SessionLock);
	return Sessions.Num();
}

void FOnlineSessionMcp::DumpSessionState()
{
	FScopeLock ScopeLock(&SessionLock);
	for (const FNamedOnlineSessionMcp& Session : Sessions)
	{
		DumpNamedSession(&Session);
	}
}

void FOnlineSessionMcp::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_Session_Interface);
	TickLanTasks(DeltaTime);
	TickPendingInvites(DeltaTime);
	SessionHeartbeats();
}

void FOnlineSessionMcp::UpdateConnectionStatus(EOnlineServerConnectionStatus::Type Status)
{
	const EOnlineServerConnectionStatus::Type OldStatus = ConnectionStatus;
	ConnectionStatus = Status;

	if (OldStatus != ConnectionStatus)
	{
		McpSubsystem->ServiceStatusUpdated(*this, Status);
	}
}

bool FOnlineSessionMcp::QueueRequest(int32 RequestingPlayerNum, const FString& URL, const FString& Verb, const FString& Payload, const FHttpRequestCompleteDelegate& ResponseDelegate) const
{
	check(RequestingPlayerNum != INDEX_NONE);

	TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	HttpRequest->OnProcessRequestComplete() = ResponseDelegate;
	HttpRequest->SetURL(URL);
	HttpRequest->SetHeader("Content-Type", "application/json");
	HttpRequest->SetVerb(Verb);
	if (!Payload.IsEmpty())
	{
		HttpRequest->SetContentAsString(Payload);
	}

	FString ErrorStr;
	const TSharedPtr<const FUniqueNetId> UserIdPtr = !McpSubsystem->IsServer() ? McpSubsystem->GetMcpIdentityService()->GetUniquePlayerId(RequestingPlayerNum) : nullptr;
	const FUniqueNetIdString UserId = UserIdPtr.IsValid() ? FUniqueNetIdString(*UserIdPtr) : FUniqueNetIdString();

	const bool bSuccess = McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr);

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Could not start session request Error: %s"), *ErrorStr);
	}

	return bSuccess;
}

bool FOnlineSessionMcp::OwnsSession(FNamedOnlineSession* Session) const
{
	bool bResult = McpSubsystem->IsServer();
	if (!McpSubsystem->IsDedicated())
	{
		const IOnlineIdentityPtr IdentityInt = McpSubsystem->GetMcpIdentityService();
		if (IdentityInt.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(Session->HostingPlayerNum);
			if (UserId.IsValid())
			{
				bResult = *UserId == *Session->OwningUserId;
			}
			else
			{
				bResult = false;
			}
		}
	}

	return bResult;
}

void FOnlineSessionMcp::TickLanTasks(float DeltaTime) const
{
	if (LANSession && LANSession->LanBeaconState > ELanBeaconState::NotUsingLanBeacon)
	{
		LANSession->Tick(DeltaTime);
	}
}

void FOnlineSessionMcp::TickPendingInvites(float DeltaTime)
{
	if (PendingInvite.bValidInvite && !CurrentSessionSearch.IsValid())
	{
		IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
		if (IdentityInt.IsValid() && OnSessionUserInviteAcceptedDelegates.IsBound() && IdentityInt->GetLoginStatus(0) == ELoginStatus::LoggedIn)
		{
			TSharedPtr<const FUniqueNetId> AcceptingUserId = IdentityInt->GetUniquePlayerId(0);

			FindSessionById(*AcceptingUserId, PendingInvite.SessionId, PendingInvite.FriendId, FOnSingleSessionResultCompleteDelegate::CreateRaw(this, &FOnlineSessionMcp::OnFindSessionByIdForPendingInviteComplete, OnSessionUserInviteAcceptedDelegates));

			// Clear the invite
			PendingInvite.bValidInvite = false;
		}
	}
}

void FOnlineSessionMcp::CheckPendingSessionInvite()
{
	FString SessionId;
	FString FriendId;
	if (FParse::Value(FCommandLine::Get(), TEXT("invitesession="), SessionId) && FParse::Value(FCommandLine::Get(), TEXT("invitefrom="), FriendId))
	{
		PendingInvite.SessionId = FUniqueNetIdString(SessionId);
		PendingInvite.FriendId = FUniqueNetIdString(FriendId);
		PendingInvite.bValidInvite = true;
	}
}

int32 FOnlineSessionMcp::GetLocalUserIdx(const FUniqueNetId& UserId) const
{
	return McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(UserId);
}

void FOnlineSessionMcp::OnFindSessionByIdForPendingInviteComplete(int32 LocalUserNum, bool bWasSuccessful, const FOnlineSessionSearchResult& SearchResult, FOnSessionUserInviteAccepted Delegates)
{
	IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
	if (IdentityInt.IsValid())
	{
		TSharedPtr<const FUniqueNetId> AcceptingUserId = IdentityInt->GetUniquePlayerId(LocalUserNum);
		Delegates.Broadcast(bWasSuccessful, LocalUserNum, AcceptingUserId, SearchResult);
	}
}

void FOnlineSessionMcp::SessionHeartbeats()
{
	const IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
	if (IdentityInt.IsValid())
	{
		const double Now = FPlatformTime::Seconds();
		FScopeLock ScopeLock(&SessionLock);

		for (int32 SessionIdx = 0; SessionIdx < Sessions.Num(); SessionIdx++)
		{
			FNamedOnlineSessionMcp* NamedSession = &Sessions[SessionIdx];

			if (!NamedSession->SessionSettings.bIsLANMatch &&
				!NamedSession->IsHeartbeatInProgress() &&
				Now - NamedSession->LastHeartbeat >= FNamedOnlineSessionMcp::HeartbeatInterval &&
				OwnsSession(NamedSession) &&
				NamedSession->SessionState != EOnlineSessionState::Destroying &&
				NamedSession->SessionInfo.IsValid()
			)
			{
				FOnlineAsyncTaskMcpUpdateSessionHeartbeat* NewTask = new FOnlineAsyncTaskMcpUpdateSessionHeartbeat(McpSubsystem, NamedSession, true, true);
				McpSubsystem->QueueAsyncTask(NewTask);
			}
		}
	}
}

uint32 FOnlineSessionMcp::StartInternetSession(FNamedOnlineSessionMcp* Session) const
{
	Session->SessionState = EOnlineSessionState::InProgress;
	FOnlineAsyncTaskMcpStartSession* NewTask = new FOnlineAsyncTaskMcpStartSession(McpSubsystem, Session, OwnsSession(Session), true);
	McpSubsystem->QueueAsyncTask(NewTask);
	return ERROR_IO_PENDING;
}

uint32 FOnlineSessionMcp::EndInternetSession(FNamedOnlineSessionMcp* Session)
{
	// Only called from EndSession/DestroySession and presumes only in InProgress state
	check(Session && Session->SessionState == EOnlineSessionState::InProgress);

	Session->SessionState = EOnlineSessionState::Ending;

	// Guaranteed to be called after the flush is complete
	FOnlineAsyncTaskMcpEndSession* NewTask = new FOnlineAsyncTaskMcpEndSession(McpSubsystem, Session, OwnsSession(Session), true);
	McpSubsystem->QueueAsyncTask(NewTask);

	return ERROR_IO_PENDING;
}

uint32 FOnlineSessionMcp::DestroyInternetSession(class FNamedOnlineSessionMcp* Session, const FOnDestroySessionCompleteDelegate& CompletionDelegate)
{
	Session->SessionState = EOnlineSessionState::Destroying;

	// Destroy the session
	FOnlineAsyncTaskMcpDestroySession* DestroyTask = new FOnlineAsyncTaskMcpDestroySession(McpSubsystem, Session, OwnsSession(Session), true, CompletionDelegate);
	McpSubsystem->QueueAsyncTask(DestroyTask);

	return ERROR_IO_PENDING;
}

void FOnlineSessionMcp::OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const class FXmppUserJid& UserJid, const TSharedRef<class FXmppMessage>& XmppMessage)
{
	if (XmppMessage->Type.StartsWith(TEXT("com.epicgames.modules.matchmaking")))
	{
		UE_LOG_ONLINE(Verbose, TEXT("FOnlineSessionMcp::OnXmppMessageReceived user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
	}

	// Only process messages from the admin
	if (UserJid.Id != TEXT("xmpp-admin"))
	{
		return;
	}

	// Handle match-making game invite
	if (XmppMessage->Type == TEXT("com.epicgames.modules.matchmaking.core.manager.GameInvite"))
	{
		TSharedPtr<FJsonObject> JsonInviteMessage;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(XmppMessage->Payload);
		if (FJsonSerializer::Deserialize(JsonReader, JsonInviteMessage) && JsonInviteMessage.IsValid())
		{
			FGameInviteMcp GameInvite;
			if (GameInvite.Serialize(JsonInviteMessage) && GameInvite.IsValid())
			{
				FUniqueNetIdString LocalUserId(Connection->GetUserJid().Id);
				FUniqueNetIdString PeerUserId(GameInvite.FromId);

				if (McpSubsystem->GetMcpFriendsService()->IsPlayerBlocked(LocalUserId, PeerUserId))
				{
					UE_LOG_ONLINE(Verbose, TEXT("FOnlineSessionMcp::OnXmppMessageReceived user=%s from=%s [%s] Ignoring because player is blocked"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type);
				}
				else
				{
					TriggerOnSessionInviteReceivedDelegates(LocalUserId, PeerUserId, GameInvite.AppId, GameInvite.InviteSessionResult);
				}
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineSessionMcp::OnXmppPresenceReceived Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
}

void FOnlineSessionMcp::RegisterVoice(const FUniqueNetId& PlayerId)
{
	if (!McpSubsystem->IsDedicated())
	{
		if (PlayerId.IsValid())
		{
			IOnlineVoicePtr VoiceInt = McpSubsystem->GetVoiceInterface();
			if (VoiceInt.IsValid())
			{
				if (!McpSubsystem->IsLocalPlayer(PlayerId))
				{
					VoiceInt->RegisterRemoteTalker(PlayerId);
				}
				else
				{
					// This is a local player. In case their PlayerState came last during replication, reprocess muting
					VoiceInt->ProcessMuteChangeNotification();
				}
			}
		}
	}
}

void FOnlineSessionMcp::UnregisterVoice(const FUniqueNetId& PlayerId)
{
	if (!McpSubsystem->IsDedicated())
	{
		IOnlineVoicePtr VoiceInt = McpSubsystem->GetVoiceInterface();
		if (VoiceInt.IsValid())
		{
			if (PlayerId.IsValid() && !McpSubsystem->IsLocalPlayer(PlayerId))
			{
				VoiceInt->UnregisterRemoteTalker(PlayerId);
			}
		}
	}
}

int FOnlineSessionMcp::GetSortWeight() const
{
	return SessionSortWeight;
}

uint32 FOnlineSessionMcp::FindInternetSession(int32 SearchingPlayerNum, const TSharedRef<FOnlineSessionSearch>& SearchSettings)
{
	FString JsonStr;
	TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&JsonStr);
	WriteSearchSettings(McpSubsystem->GetInstanceName(), JsonWriter, *SearchSettings);
	JsonWriter->Close();

	static int QueryIndex = 0;
	SearchSettings->PlatformHash = QueryIndex++;

	FOnlineAsyncTaskMcpFindSession* NewTask = new FOnlineAsyncTaskMcpFindSession(McpSubsystem, SearchingPlayerNum, JsonStr, SearchSettings->PlatformHash, SearchSettings);
	McpSubsystem->QueueAsyncTask(NewTask);

	return ERROR_IO_PENDING;
}

uint32 FOnlineSessionMcp::FindLANSession()
{
	uint32 Return = ERROR_IO_PENDING;

	if (!LANSession)
	{
		LANSession = new FLANSession();
	}

	// Recreate the unique identifier for this client
	GenerateNonce((uint8*)&LANSession->LanNonce, 8);

	FOnValidResponsePacketDelegate ResponseDelegate = FOnValidResponsePacketDelegate::CreateRaw(this, &FOnlineSessionMcp::OnValidResponsePacketReceived);
	FOnSearchingTimeoutDelegate TimeoutDelegate = FOnSearchingTimeoutDelegate::CreateRaw(this, &FOnlineSessionMcp::OnLANSearchTimeout);

	FNboSerializeToBufferMcp Packet(LAN_BEACON_MAX_PACKET_SIZE);
	LANSession->CreateClientQueryPacket(Packet, LANSession->LanNonce);
	if (Packet.HasOverflow() || LANSession->Search(Packet, ResponseDelegate, TimeoutDelegate) == false)
	{
		Return = E_FAIL;
		delete LANSession;
		LANSession = NULL;

		CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::Failed;

		// Just trigger the delegate as having failed
		TriggerOnFindSessionsCompleteDelegates(false);
	}
	return Return;
}

uint32 FOnlineSessionMcp::JoinLANSession(int32 PlayerNum, class FNamedOnlineSession* Session, const class FOnlineSession* SearchSession)
{
	uint32 Result = E_FAIL;
	Session->SessionState = EOnlineSessionState::Pending;

	if (Session->SessionInfo.IsValid())
	{
		// Copy the session info over
		const FOnlineSessionInfoMcp* SearchSessionInfo = (const FOnlineSessionInfoMcp*)SearchSession->SessionInfo.Get();
		FOnlineSessionInfoMcp* SessionInfo = (FOnlineSessionInfoMcp*)Session->SessionInfo.Get();

		uint32 IpAddr;
		SearchSessionInfo->HostAddr->GetIp(IpAddr);
		SessionInfo->HostAddr = ISocketSubsystem::Get()->CreateInternetAddr(IpAddr, SearchSessionInfo->HostAddr->GetPort());
		Result = ERROR_SUCCESS;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Session (%s) has invalid session info"), *Session->SessionName.ToString());
	}
	return Result;
}

uint32 FOnlineSessionMcp::JoinInternetSession(int32 PlayerNum, FNamedOnlineSession* Session, const FOnlineSession* SearchSession)
{
	uint32 Result = E_FAIL;
	Session->SessionState = EOnlineSessionState::Pending;

	if (Session->SessionInfo.IsValid())
	{
		FOnlineSessionInfoMcp* McpSessionInfo = (FOnlineSessionInfoMcp*)(Session->SessionInfo.Get());
		if (McpSessionInfo->SessionId.IsValid())
		{
			// Copy the session info over
			const FOnlineSessionInfoMcp* SearchSessionInfo = (const FOnlineSessionInfoMcp*)SearchSession->SessionInfo.Get();
			McpSessionInfo->HostAddr = SearchSessionInfo->HostAddr;

			IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
			if (IdentityInt.IsValid())
			{
				TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(PlayerNum);
				if (UserId.IsValid())
				{
					FOnlineAsyncTaskMcpJoinSession* NewTask = new FOnlineAsyncTaskMcpJoinSession(McpSubsystem, (FNamedOnlineSessionMcp*)Session, UserId->ToString());
					McpSubsystem->QueueAsyncTask(NewTask);
					Result = ERROR_IO_PENDING;
				}
				else
				{
					UE_LOG_ONLINE(Warning, TEXT("Session (%s) invalid user id (%d)"), *Session->SessionName.ToString(), PlayerNum);
				}
			}
			else
			{
				UE_LOG_ONLINE(Warning, TEXT("No identity interface trying to join session (%s)"), *Session->SessionName.ToString());
			}
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Session (%s) has invalid session info"), *Session->SessionName.ToString());
	}

	return Result;
}

void FOnlineSessionMcp::OnValidQueryPacketReceived(uint8* PacketData, int32 PacketLength, uint64 ClientNonce)
{
	// Iterate through all registered sessions and respond for each LAN match
	FScopeLock ScopeLock(&SessionLock);
	for (int32 SessionIndex = 0; SessionIndex < Sessions.Num(); SessionIndex++)
	{
		FNamedOnlineSession* Session = &Sessions[SessionIndex];

		// Don't respond to query if the session is not a joinable LAN match.
		if (Session)
		{
			const FOnlineSessionSettings& Settings = Session->SessionSettings;

			const bool bIsMatchInProgress = Session->SessionState == EOnlineSessionState::InProgress;

			const bool bIsMatchJoinable = Settings.bIsLANMatch &&
				(!bIsMatchInProgress || Settings.bAllowJoinInProgress) &&
				Settings.NumPublicConnections > 0;

			if (bIsMatchJoinable)
			{
				FNboSerializeToBufferMcp Packet(LAN_BEACON_MAX_PACKET_SIZE);
				// Create the basic header before appending additional information
				LANSession->CreateHostResponsePacket(Packet, ClientNonce);

				// Add all the session details
				AppendSessionToPacket(Packet, Session);

				// Broadcast this response so the client can see us
				LANSession->BroadcastPacket(Packet, Packet.GetByteCount());
			}
		}
	}
}

void FOnlineSessionMcp::OnValidResponsePacketReceived(uint8* PacketData, int32 PacketLength)
{
	// Create an object that we'll copy the data to
	FOnlineSessionSettings NewServer;
	if (CurrentSessionSearch.IsValid())
	{
		// Add space in the search results array
		FOnlineSessionSearchResult* NewResult = new(CurrentSessionSearch->SearchResults) FOnlineSessionSearchResult();
		FOnlineSession* NewSession = &NewResult->Session;

		// Prepare to read data from the packet
		FNboSerializeFromBufferMcp Packet(PacketData, PacketLength);

		ReadSessionFromPacket(Packet, NewSession);

		// NOTE: we don't notify until the timeout happens
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Failed to create new online game settings object"));
	}
}

void FOnlineSessionMcp::OnLANSearchTimeout()
{
	// See if there were any sessions that were marked as hosting before the search started
	bool bWasHosting = false;

	{
		FScopeLock ScopeLock(&SessionLock);
		for (int32 SessionIdx = 0; SessionIdx < Sessions.Num(); SessionIdx++)
		{
			FNamedOnlineSessionMcp& Session = Sessions[SessionIdx];
			if (Session.SessionSettings.bShouldAdvertise &&
				Session.SessionSettings.bIsLANMatch &&
				McpSubsystem->IsServer())
			{
				bWasHosting = true;
				break;
			}
		}
	}

	if (bWasHosting)
	{
		FOnValidQueryPacketDelegate QueryPacketDelegate = FOnValidQueryPacketDelegate::CreateRaw(this, &FOnlineSessionMcp::OnValidQueryPacketReceived);
		// Maintain lan beacon if there was a session that was marked as hosting
		if (LANSession->Host(QueryPacketDelegate))
		{
			UE_LOG_ONLINE(Warning, TEXT("Failed to restart hosted LAN session after search completion"));
		}
	}
	else
	{
		// Stop future timeouts since we aren't searching any more
		LANSession->StopLANSession();
	}

	if (CurrentSessionSearch.IsValid())
	{
		if (CurrentSessionSearch->SearchResults.Num() > 0)
		{
			// Allow game code to sort the servers
			CurrentSessionSearch->SortSearchResults();
		}
		CurrentSessionSearch->SearchState = EOnlineAsyncTaskState::Done;

		CurrentSessionSearch = NULL;
	}

	// Trigger the delegate as complete
	TriggerOnFindSessionsCompleteDelegates(true);
}

void FOnlineSessionMcp::AppendSessionToPacket(class FNboSerializeToBufferMcp& Packet, class FOnlineSession* Session)
{
	/** Owner of the session */
	Packet << *StaticCastSharedPtr<const FUniqueNetIdString>(Session->OwningUserId)
		<< Session->OwningUserName
		<< Session->NumOpenPrivateConnections
		<< Session->NumOpenPublicConnections;

	// Write host info (host addr, session id, and key)
	Packet << *StaticCastSharedPtr<FOnlineSessionInfoMcp>(Session->SessionInfo);

	// Now append per game settings
	AppendSessionSettingsToPacket(Packet, &Session->SessionSettings);
}

void FOnlineSessionMcp::AppendSessionSettingsToPacket(class FNboSerializeToBufferMcp& Packet, FOnlineSessionSettings* SessionSettings)
{
#if DEBUG_LAN_BEACON
	UE_LOG_ONLINE(Verbose, TEXT("Sending session settings to client"));
#endif

	// Members of the session settings class
	Packet << SessionSettings->NumPublicConnections
		<< SessionSettings->NumPrivateConnections
		<< (uint8)SessionSettings->bShouldAdvertise
		<< (uint8)SessionSettings->bIsLANMatch
		<< (uint8)SessionSettings->bIsDedicated
		<< (uint8)SessionSettings->bUsesStats
		<< (uint8)SessionSettings->bAllowJoinInProgress
		<< (uint8)SessionSettings->bAllowInvites
		<< (uint8)SessionSettings->bUsesPresence
		<< (uint8)SessionSettings->bAllowJoinViaPresence
		<< (uint8)SessionSettings->bAllowJoinViaPresenceFriendsOnly
		<< (uint8)SessionSettings->bAntiCheatProtected
		<< SessionSettings->BuildUniqueId;

	// First count number of advertised keys
	int32 NumAdvertisedProperties = 0;
	for (FSessionSettings::TConstIterator It(SessionSettings->Settings); It; ++It)
	{
		const FOnlineSessionSetting& Setting = It.Value();
		if (Setting.AdvertisementType >= EOnlineDataAdvertisementType::ViaOnlineService)
		{
			NumAdvertisedProperties++;
		}
	}

	// Add count of advertised keys and the data
	Packet << (int32)NumAdvertisedProperties;
	for (FSessionSettings::TConstIterator It(SessionSettings->Settings); It; ++It)
	{
		if (!Packet.HasOverflow())
		{
			const FOnlineSessionSetting& Setting = It.Value();
			if (Setting.AdvertisementType >= EOnlineDataAdvertisementType::ViaOnlineService)
			{
				Packet << It.Key();
				Packet << Setting;
#if DEBUG_LAN_BEACON
				UE_LOG_ONLINE(Verbose, TEXT("%s"), *Setting.ToString());
#endif
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Overflow serializing session settings in LAN broadcast packet."));
			break;
		}
	}
}

void FOnlineSessionMcp::ReadSessionFromPacket(class FNboSerializeFromBufferMcp& Packet, class FOnlineSession* Session)
{
#if DEBUG_LAN_BEACON
	UE_LOG_ONLINE(Verbose, TEXT("Reading session information from server"));
#endif

	/** Owner of the session */
	FUniqueNetIdString* UniqueId = new FUniqueNetIdString;
	Packet >> *UniqueId
		>> Session->OwningUserName
		>> Session->NumOpenPrivateConnections
		>> Session->NumOpenPublicConnections;

	Session->OwningUserId = MakeShareable(UniqueId);

	// Allocate and read the connection data
	FOnlineSessionInfoMcp* SessionInfo = new FOnlineSessionInfoMcp();
	SessionInfo->HostAddr = ISocketSubsystem::Get()->CreateInternetAddr();
	Packet >> *SessionInfo;
	Session->SessionInfo = MakeShareable(SessionInfo);

	// Read any per object data using the server object
	ReadSettingsFromPacket(Packet, Session->SessionSettings);
}

void FOnlineSessionMcp::ReadSettingsFromPacket(class FNboSerializeFromBufferMcp& Packet, FOnlineSessionSettings& SessionSettings)
{
#if DEBUG_LAN_BEACON
	UE_LOG_ONLINE(Verbose, TEXT("Reading game settings from server"));
#endif

	// Clear out any old settings
	SessionSettings.Settings.Empty();

	// Members of the session settings class
	Packet >> SessionSettings.NumPublicConnections
		>> SessionSettings.NumPrivateConnections;
	uint8 Read = 0;
	// Read all the bools as bytes
	Packet >> Read;
	SessionSettings.bShouldAdvertise = !!Read;
	Packet >> Read;
	SessionSettings.bIsLANMatch = !!Read;
	Packet >> Read;
	SessionSettings.bIsDedicated = !!Read;
	Packet >> Read;
	SessionSettings.bUsesStats = !!Read;
	Packet >> Read;
	SessionSettings.bAllowJoinInProgress = !!Read;
	Packet >> Read;
	SessionSettings.bAllowInvites = !!Read;
	Packet >> Read;
	SessionSettings.bUsesPresence = !!Read;
	Packet >> Read;
	SessionSettings.bAllowJoinViaPresence = !!Read;
	Packet >> Read;
	SessionSettings.bAllowJoinViaPresenceFriendsOnly = !!Read;
	Packet >> Read;
	SessionSettings.bAntiCheatProtected = !!Read;

	// BuildId
	Packet >> SessionSettings.BuildUniqueId;

	// Now read the contexts and properties from the settings class
	int32 NumAdvertisedProperties = 0;
	// First, read the number of advertised properties involved, so we can presize the array
	Packet >> NumAdvertisedProperties;
	if (Packet.HasOverflow() == false)
	{
		FName Key;
		// Now read each context individually
		for (int32 Index = 0;
		     Index < NumAdvertisedProperties && Packet.HasOverflow() == false;
		     Index++)
		{
			FOnlineSessionSetting Setting;
			Packet >> Key;
			Packet >> Setting;
			SessionSettings.Set(Key, Setting);

#if DEBUG_LAN_BEACON
			UE_LOG_ONLINE(Verbose, TEXT("%s"), *Setting->ToString());
#endif
		}
	}

	// If there was an overflow, treat the string settings/properties as broken
	if (Packet.HasOverflow())
	{
		SessionSettings.Settings.Empty();
		UE_LOG_ONLINE(Verbose, TEXT("Packet overflow detected in ReadGameSettingsFromPacket()"));
	}
}

uint32 FOnlineSessionMcp::CreateLANSession(int32 HostingPlayerNum, FNamedOnlineSession* Session)
{
	check(Session);
	uint32 Result = ERROR_SUCCESS;

	// Setup the host session info
	FOnlineSessionInfoMcp* NewSessionInfo = new FOnlineSessionInfoMcp();
	NewSessionInfo->InitLAN();
	Session->SessionInfo = MakeShareable(NewSessionInfo);

	// Don't create a the beacon if advertising is off
	if (Session->SessionSettings.bShouldAdvertise)
	{
		if (!LANSession)
		{
			LANSession = new FLANSession();
		}

		FOnValidQueryPacketDelegate QueryPacketDelegate = FOnValidQueryPacketDelegate::CreateRaw(this, &FOnlineSessionMcp::OnValidQueryPacketReceived);
		if (!LANSession->Host(QueryPacketDelegate))
		{
			Result = E_FAIL;
		}
	}

	return Result;
}

uint32 FOnlineSessionMcp::CreateInternetSession(int32 HostingPlayerNum, FNamedOnlineSession* Session)
{
	FString JsonStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonStr);
	WriteNamedSession(McpSubsystem->GetInstanceName(), Writer, Session);
	Writer->Close();

	FOnlineAsyncTaskMcpCreateSession* NewTask = new FOnlineAsyncTaskMcpCreateSession(McpSubsystem, (FNamedOnlineSessionMcp*)Session, true, true);
	NewTask->JsonRequestStr = JsonStr;
	McpSubsystem->QueueAsyncTask(NewTask);

	return ERROR_IO_PENDING;
}
