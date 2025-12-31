#pragma once

#include "GameServiceMcp.h"
#include "OnlineSessionInterface.h"
#include "LANBeacon.h"

class FNamedOnlineSessionMcp : public FNamedOnlineSession
{
public:
	static double HeartbeatInterval;

	FNamedOnlineSessionMcp(FName InSessionName, const FOnlineSession& Session);
	FNamedOnlineSessionMcp(FName InSessionName, const FOnlineSessionSettings& InSessionSettings);

	bool IsHeartbeatInProgress() const
	{
		check(IsInGameThread());
		return bHeartbeatInProgress > 0;
	}

	void SetUpdating(bool bUpdating)
	{
		check(IsInGameThread());
		if (bUpdating)
			++bHeartbeatInProgress;
		else
			--bHeartbeatInProgress;
	}

	void Touch(double Offset)
	{
		LastHeartbeat = FPlatformTime::Seconds() + Offset;
	}

	int32 bHeartbeatInProgress;
	double LastHeartbeat;
	int32 NumHeartbeatFailures = 0;
	int32 NumPendingAddRegistrants = 0;
	int32 NumPendingRemoveRegistrants;
};

class FOnlineSessionMcp : public IOnlineSession, public FGameServiceMcp, public TSharedFromThis<FOnlineSessionMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineSessionMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineSessionMcp() override {}

	
protected:
	//~ Begin FGameServiceMcp interface
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;
	//~ End FGameServiceMcp interface

	
	//~ Begin IOnlineSession interface
	virtual FNamedOnlineSession* AddNamedSession(FName SessionName, const FOnlineSessionSettings& SessionSettings) override
	{
		FScopeLock ScopeLock(&SessionLock);
		return new(Sessions)FNamedOnlineSessionMcp(SessionName, SessionSettings);
	}

	virtual FNamedOnlineSession* AddNamedSession(FName SessionName, const FOnlineSession& Session) override
	{
		FScopeLock ScopeLock(&SessionLock);
		return new(Sessions)FNamedOnlineSessionMcp(SessionName, Session);
	}

public:
	virtual FNamedOnlineSession* GetNamedSession(FName SessionName) override
	{
		FScopeLock ScopeLock(&SessionLock);
		for (FNamedOnlineSessionMcp& Session : Sessions)
		{
			if (Session.SessionName == SessionName)
			{
				return &Session;
			}
		}
		return nullptr;
	}

	virtual void RemoveNamedSession(FName SessionName) override
	{
		FScopeLock ScopeLock(&SessionLock);
		for (auto It = Sessions.CreateIterator(); It; ++It)
		{
			if (It->SessionName == SessionName)
			{
				Sessions.RemoveAtSwap(It.GetIndex());
				return;
			}
		}
	}

	virtual bool HasPresenceSession() override
	{
		FScopeLock ScopeLock(&SessionLock);
		for (auto it = Sessions.CreateIterator(); it; ++it)
		{
			if (it->SessionSettings.bUsesPresence)
			{
				return true;
			}
		}
		return false;
	}

	virtual EOnlineSessionState::Type GetSessionState(FName SessionName) const override
	{
		FScopeLock ScopeLock(&SessionLock);
		for (const FNamedOnlineSessionMcp& Session : Sessions)
		{
			if (Session.SessionName == SessionName)
			{
				return Session.SessionState;
			}
		}
		return EOnlineSessionState::NoSession;
	}

	virtual bool CreateSession(int32 HostingPlayerNum, FName SessionName, const FOnlineSessionSettings& NewSessionSettings) override;
	virtual bool CreateSession(const FUniqueNetId& HostingPlayerId, FName SessionName, const FOnlineSessionSettings& NewSessionSettings) override;
	virtual bool StartSession(FName SessionName) override;
	virtual bool UpdateSession(FName SessionName, FOnlineSessionSettings& UpdatedSessionSettings, bool bShouldRefreshOnlineData = true) override;
	virtual bool EndSession(FName SessionName) override;
	virtual bool DestroySession(FName SessionName, const FOnDestroySessionCompleteDelegate& CompletionDelegate = FOnDestroySessionCompleteDelegate()) override;
	virtual bool IsPlayerInSession(FName SessionName, const FUniqueNetId& UniqueId) override;
	virtual bool StartMatchmaking(const TArray<TSharedRef<const FUniqueNetId>>& LocalPlayers, FName SessionName, const FOnlineSessionSettings& NewSessionSettings, TSharedRef<FOnlineSessionSearch>& SearchSettings) override;
	virtual bool CancelMatchmaking(int32 SearchingPlayerNum, FName SessionName) override;
	virtual bool CancelMatchmaking(const FUniqueNetId& SearchingPlayerId, FName SessionName) override;
	virtual bool FindSessions(int32 SearchingPlayerNum, const TSharedRef<FOnlineSessionSearch>& SearchSettings) override;
	virtual bool FindSessions(const FUniqueNetId& SearchingPlayerId, const TSharedRef<FOnlineSessionSearch>& SearchSettings) override;
	virtual bool FindSessionById(const FUniqueNetId& SearchingUserId, const FUniqueNetId& SessionId, const FUniqueNetId& FriendId, const FOnSingleSessionResultCompleteDelegate& CompletionDelegate) override;
	virtual bool CancelFindSessions() override;
	virtual bool PingSearchResults(const FOnlineSessionSearchResult& SearchResult) override;
	virtual bool JoinSession(int32 PlayerNum, FName SessionName, const FOnlineSessionSearchResult& DesiredSession) override;
	virtual bool JoinSession(const FUniqueNetId& LocalUserId, FName SessionName, const FOnlineSessionSearchResult& DesiredSession) override;
	virtual bool FindFriendSession(int32 LocalUserNum, const FUniqueNetId& Friend) override;
	virtual bool FindFriendSession(const FUniqueNetId& LocalUserId, const FUniqueNetId& Friend) override;
	virtual bool SendSessionInviteToFriend(int32 LocalUserNum, FName SessionName, const FUniqueNetId& Friend) override;
	virtual bool SendSessionInviteToFriend(const FUniqueNetId& LocalUserId, FName SessionName, const FUniqueNetId& Friend) override;
	virtual bool SendSessionInviteToFriends(int32 LocalUserNum, FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Friends) override;
	virtual bool SendSessionInviteToFriends(const FUniqueNetId& LocalUserId, FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Friends) override;
	virtual bool GetResolvedConnectString(FName SessionName, FString& ConnectInfo) override;
	virtual bool GetResolvedConnectString(const FOnlineSessionSearchResult& SearchResult, FName PortType, FString& ConnectInfo) override;
	virtual FOnlineSessionSettings* GetSessionSettings(FName SessionName) override;
	virtual bool RegisterPlayer(FName SessionName, const FUniqueNetId& PlayerId, bool bWasInvited) override;
	virtual bool RegisterPlayers(FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Players, bool bWasInvited = false) override;
	virtual bool UnregisterPlayer(FName SessionName, const FUniqueNetId& PlayerId) override;
	virtual bool UnregisterPlayers(FName SessionName, const TArray<TSharedRef<const FUniqueNetId>>& Players) override;
	virtual void RegisterLocalPlayer(const FUniqueNetId& PlayerId, FName SessionName, const FOnRegisterLocalPlayerCompleteDelegate& Delegate) override;
	virtual void UnregisterLocalPlayer(const FUniqueNetId& PlayerId, FName SessionName, const FOnUnregisterLocalPlayerCompleteDelegate& Delegate) override;
	virtual int32 GetNumSessions() override;
	virtual void DumpSessionState() override;
	//~ End IOnlineSession interface

	/**
	 * Session tick for various background tasks
	 */
	void Tick(float DeltaTime);

	/**
	 * Update the connection status of the session interface
	 *
	 * @param Status new connection status
	 */
	void UpdateConnectionStatus(EOnlineServerConnectionStatus::Type Status);

	/**
	 *	Create a search result from a search result response
	 *
	 * @param JsonObject Search result
	 */
	void ParseSearchResult(const TSharedRef<FJsonObject>& JsonObject) const;

	/**
	 * Registers all local players with the current session
	 *
	 * @param Session the session that they are registering in
	 */
	void RegisterLocalPlayers(FNamedOnlineSession* Session);

	/**
	 * Queues an HTTP request to be sent to the MCP backend
	 * 
	 * @param RequestingPlayerNum the local user index making the request
	 * @param URL the URL to send the request to
	 * @param Verb the HTTP verb to use for the request
	 * @param Payload the payload to send with the request
	 * @param ResponseDelegate delegate to be called when the request is complete
	 * @return true if the request was successfully queued
	 */
	bool QueueRequest(int32 RequestingPlayerNum, const FString& URL, const FString& Verb, const FString& Payload, const FHttpRequestCompleteDelegate& ResponseDelegate) const;

	/**
	 * Registers and updates voice data for the given player id
	 *
	 * @param PlayerId player to register with the voice subsystem
	 */
	void RegisterVoice(const FUniqueNetId& PlayerId);

	/**
	 * Unregisters a given player id from the voice subsystem
	 *
	 * @param PlayerId player to unregister with the voice subsystem
	 */
	void UnregisterVoice(const FUniqueNetId& PlayerId);

	/**
	 * Gets the sort weight for this session implementation
	 *
	 * @return sort weight
	 */
	int GetSortWeight() const;

private:
	/**
	 * Builds an MCP query and submits it to the backend
	 *
	 * @return an Error/success code
	 */
	uint32 FindInternetSession(int SearchingPlayerNum, const TSharedRef<FOnlineSessionSearch>& SearchSettings);

	/**
	 * Builds a LAN search query and broadcasts it
	 *
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 FindLANSession();

	/**
	 *	Join a LAN session
	 * 
	 * @param PlayerNum local index of the user initiating the request
	 * @param Session newly allocated session with join information
	 * @param SearchSession the desired session to join
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 JoinLANSession(int32 PlayerNum, class FNamedOnlineSession* Session, const class FOnlineSession* SearchSession);

	/**
	 *	Join a game server session, advertised on the MCP backend
	 * 
	 * @param PlayerNum local index of the user initiating the request
	 * @param Session newly allocated session with join information
	 * @param SearchSession the desired session to join
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 JoinInternetSession(int32 PlayerNum, FNamedOnlineSession* Session, const FOnlineSession* SearchSession);

	/**
	 * Delegate triggered when the LAN beacon has detected a valid client request has been received
	 *
	 * @param PacketData packet data sent by the requesting client with header information removed
	 * @param PacketLength length of the packet not including header size
	 * @param ClientNonce the nonce returned by the client to return with the server packet
	 */
	void OnValidQueryPacketReceived(uint8* PacketData, int32 PacketLength, uint64 ClientNonce);

	/**
	 * Delegate triggered when the LAN beacon has detected a valid host response to a client request has been received
	 *
	 * @param PacketData packet data sent by the requesting client with header information removed
	 * @param PacketLength length of the packet not including header size
	 */
	void OnValidResponsePacketReceived(uint8* PacketData, int32 PacketLength);

	/**
	 * Delegate triggered when the LAN beacon has finished searching (some time after last received host packet)
	 */
	void OnLANSearchTimeout();

	/**
	 * Adds the game session data to the packet that is sent by the host
	 * in response to a server query
	 *
	 * @param Packet the writer object that will encode the data
	 * @param Session the session to add to the packet
	 */
	void AppendSessionToPacket(class FNboSerializeToBufferMcp& Packet, class FOnlineSession* Session);

	/**
	 * Adds the game settings data to the packet that is sent by the host
	 * in response to a server query
	 *
	 * @param Packet the writer object that will encode the data
	 * @param SessionSettings the session settings to add to the packet
	 */
	void AppendSessionSettingsToPacket(class FNboSerializeToBufferMcp& Packet, FOnlineSessionSettings* SessionSettings);

	/**
	 * Reads the settings data from the packet and applies it to the
	 * specified object
	 *
	 * @param Packet the reader object that will read the data
	 * @param Session the session to copy the data to
	 */
	void ReadSessionFromPacket(class FNboSerializeFromBufferMcp& Packet, class FOnlineSession* Session);

	/**
	 * Reads the settings data from the packet and applies it to the
	 * specified object
	 *
	 * @param Packet the reader object that will read the data
	 * @param SessionSettings the session settings to copy the data to
	 */
	void ReadSettingsFromPacket(class FNboSerializeFromBufferMcp& Packet, FOnlineSessionSettings& SessionSettings);

	/**
	 *	Create a local LAN session, managed by a beacon on the host
	 * 
	 * @param HostingPlayerNum local index of the user initiating the request
	 * @param Session newly allocated session to create
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 CreateLANSession(int32 HostingPlayerNum, class FNamedOnlineSession* Session);

	/**
	 *	Create a game server session, advertised on the MCP backend
	 * 
	 * @param HostingPlayerNum local index of the user initiating the request
	 * @param Session newly allocated session to create
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 CreateInternetSession(int32 HostingPlayerNum, class FNamedOnlineSession* Session);

	/**
	 * Determine if we own the given session
	 *
	 * @param Session session to evaluate
	 *
	 * @return true if we own the session, false otherwise
	 */
	bool OwnsSession(FNamedOnlineSession* Session) const;

	/**
	 * Ticks any lan beacon background tasks
	 *
	 * @param DeltaTime the time since the last tick
	 */
	void TickLanTasks(float DeltaTime) const;

	/**
	 * Tick invites captured from the command line
	 * Waits for a delegate to be listening before triggering
	 */
	void TickPendingInvites(float DeltaTime);

	/**
	 * Parse the command line for invite/join information at launch
	 */
	void CheckPendingSessionInvite();

	/**
	 * Get the local user index from their unique net id
	 * @param UserId Unique net id of the user
	 * @return Local user index, or -1 if not found
	 */
	int32 GetLocalUserIdx(const FUniqueNetId& UserId) const;

	/**
	 * Delegate fired when finding a session by id for a pending invite completes
	 */
	void OnFindSessionByIdForPendingInviteComplete(int32 LocalUserNum, bool bWasSuccessful, const FOnlineSessionSearchResult& SearchResult, FOnSessionUserInviteAccepted Delegates);

	/**
	 * Perform heartbeats for all active sessions
	 */
	void SessionHeartbeats();

	/**
	 *	Start  an internet session, advertised on the MCP backend
	 * 
	 * @param Session session to start
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 StartInternetSession(FNamedOnlineSessionMcp* Session) const;

	/**
	 *	End an internet session, advertised on the MCP backend
	 * 
	 * @param Session session to end
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 EndInternetSession(FNamedOnlineSessionMcp* Session);

	/**
	 *	Destroy an internet session, advertised on the MCP backend
	 * 
	 * @param Session session to destroy
	 * 
	 * @return ERROR_SUCCESS if successful, an error code otherwise
	 */
	uint32 DestroyInternetSession(class FNamedOnlineSessionMcp* Session, const FOnDestroySessionCompleteDelegate& CompletionDelegate);

	/**
	 * Delegate fired when an XMPP message is received
	 */
	void OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const class FXmppUserJid& UserJid, const TSharedRef<class FXmppMessage>& XmppMessage);

	
private:
	/** Time of last heartbeat check */
	double LastHeartbeatCheck;

	/** XMPP message delegate handle */
	FDelegateHandle OnXmppMessageReceivedDelegateHandle;

	/** Instance of a LAN session for hosting/client searches */
	FLANSession* LANSession;

	/** Any invite/join from the command line */
	struct FPendingInviteData
	{
		FUniqueNetIdString SessionId;
		FUniqueNetIdString FriendId;
		bool bValidInvite;
	};

	/** Contains information about a join/invite parsed from the commandline */
	FPendingInviteData PendingInvite;

	/** Critical sections for thread safe operation of session lists */
	mutable FCriticalSection SessionLock;

	/** Current session settings */
	TArray<FNamedOnlineSessionMcp> Sessions;

PACKAGE_SCOPE:
	/** Current search object */
	TSharedPtr<FOnlineSessionSearch> CurrentSessionSearch;

	/** Session sort weight */
	int SessionSortWeight;

	FString CreateSessionUrl;
	FString ExistingSessionUrl;
	FString ExistingSessionHeartbeatUrl;
	FString JoinSessionUrl;
	FString StartSessionUrl;
	FString EndSessionUrl;
	FString InviteSessionUrl;
	FString RegisterPlayerUrl;
	FString FindSessionsUrl;
	FString FindPlayerUrl;

	/** Session URL config */
	FUrlConfig UrlConfig;
};

typedef TSharedPtr<class FOnlineSessionMcp, ESPMode::ThreadSafe> FOnlineSessionMcpPtr;
