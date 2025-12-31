#pragma once

#include "GameServiceMcp.h"
#include "OnlineFriendsInterface.h"
#include "XmppConnection.h"
#include "XmppMessages.h"

#define ONLINE_JSON_SERIALIZE_NETID(PropName, PropValue) ONLINE_JSON_SERIALIZE(PropName, ((FUniqueNetIdString&)(*PropValue)).UniqueNetIdStr)

// ----------------------------------------------------------------------------------------------------
// XMPP notification payloads

/**
 * Blocked player addition XMPP notification payload (com.epicgames.friends.core.apiobjects.BlockListEntryAdded)
 */
struct FOnlineBlockedPlayerAddMcp : FOnlineJsonSerializable
{
	TSharedRef<const FUniqueNetId> UserId;

	FOnlineBlockedPlayerAddMcp(const FString& InUserId = "")
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
	END_ONLINE_JSON_SERIALIZER
};

/**
 * Clear blocked player list XMPP notification payload (com.epicgames.friends.core.apiobjects.BlockListReset)
 */
struct FOnlineBlockedPlayerListResetMcp : FOnlineJsonSerializable
{
	BEGIN_ONLINE_JSON_SERIALIZER
	END_ONLINE_JSON_SERIALIZER
};

/**
 * Blocked player list XMPP notification payload (com.epicgames.friends.core.apiobjects.BlockListDTO)
 */
struct FOnlineBlockedPlayerListUpdateMcp : FOnlineJsonSerializable
{
	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_ARRAY("blockedUsers", BlockedUsers);
	END_ONLINE_JSON_SERIALIZER

	TArray<FString> BlockedUsers;
};

/**
 * Blocked player removal XMPP notification payload (com.epicgames.friends.core.apiobjects.BlockListEntryRemoved)
 */
struct FOnlineBlockedPlayerRemoveMcp : FOnlineJsonSerializable
{
	FOnlineBlockedPlayerRemoveMcp(const FString& InUserId = "")
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
	END_ONLINE_JSON_SERIALIZER

	TSharedRef<const FUniqueNetId> UserId;
};

/**
 * Friend removal XMPP notification payload (com.epicgames.friends.core.apiobjects.FriendRemoval)
 */
struct FOnlineFriendRemovalMcp : FOnlineJsonSerializable
{
	FOnlineFriendRemovalMcp(const FString& InUserId = "", const FString& InReason = "")
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)),
		  Reason(InReason) {}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
		ONLINE_JSON_SERIALIZE("reason", Reason);
	END_ONLINE_JSON_SERIALIZER

	TSharedRef<const FUniqueNetId> UserId;
	FString Reason;
};

// ----------------------------------------------------------------------------------------------------

/**
 * Blocked player info from MCP backend
 */
struct FOnlineBlockedPlayerMcp : FOnlineBlockedPlayer, FOnlineJsonSerializable
{
	FOnlineBlockedPlayerMcp(const FString& InUserId)
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

	//~ Begin FOnlineBlockedPlayer interface
	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& Platform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	//~ End FOnlineBlockedPlayer interface

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
	END_ONLINE_JSON_SERIALIZER

private:
	/** Helper to extract account data attribute */
	bool GetAccountData(const FString& AttrName, FString& OutAttrValue) const;

	/** Account ID */
	TSharedRef<const FUniqueNetId> UserId;

	/** Cached account data */
	TMap<FString, FString> AccountData;
};

/**
 * Friend info from MCP backend (com.epicgames.friends.core.apiobjects.Friend)
 */
class FOnlineFriendMcp : public FOnlineFriend, public FOnlineJsonSerializable
{
public:
	FOnlineFriendMcp(FOnlineSubsystemMcp* InMcpSubsystem, const FString& InUserId = "", const FString& InInviteStatus = "", const FString& InInviteDirection = "")
		: McpSubsystem(InMcpSubsystem),
		  UserId(MakeShared<FUniqueNetIdString>(InUserId)),
		  InviteStatus(InInviteStatus),
		  InviteDirection(InInviteDirection) {}

	//~ Begin FOnlineFriend interface
	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& Platform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual EInviteStatus::Type GetInviteStatus() const override;
	virtual const FOnlineUserPresence& GetPresence() const override;
	//~ End FOnlineFriend interface

	/**
	 * Converts status and direction strings to EInviteStatus::Type
	 * @param InviteStatusStr Invite status string
	 * @param InviteDirectionStr Invite direction string
	 * @return Status of the invite
	 */
	EInviteStatus::Type ToInviteStatus(const FString& InviteStatusStr, const FString& InviteDirectionStr) const
	{
		if (InviteStatusStr == "ACCEPTED")
		{
			return EInviteStatus::Accepted;
		}
		if (InviteStatusStr == "PENDING" && InviteDirectionStr == "OUTBOUND")
		{
			return EInviteStatus::PendingOutbound;
		}
		if (InviteStatusStr == "PENDING" && InviteDirectionStr == "INBOUND")
		{
			return EInviteStatus::PendingInbound;
		}
		return EInviteStatus::Unknown;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
		ONLINE_JSON_SERIALIZE("status", InviteStatus);
		ONLINE_JSON_SERIALIZE("direction", InviteDirection);
	END_ONLINE_JSON_SERIALIZER

private:
	/** Helper to extract account data attribute */
	bool GetAccountData(const FString& AttrName, FString& OutAttrValue) const;

	/** Owning subsystem */
	FOnlineSubsystemMcp* McpSubsystem;

	/** Account ID */
	TSharedRef<const FUniqueNetId> UserId;

	/** Invite status and direction strings from MCP */
	FString InviteStatus;
	FString InviteDirection;

	/** Cached account data */
	TMap<FString, FString> AccountData;

	friend class FOnlineFriendsMcp;
};

/**
 * Recent player info from MCP backend
 */
class FOnlineRecentPlayerMcp : public FOnlineRecentPlayer, public FOnlineJsonSerializable
{
public:
	FOnlineRecentPlayerMcp(const FString& InUserId)
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

	//~ Begin FOnlineRecentPlayer interface
	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& Platform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual FDateTime GetLastSeen() const override;
	//~ End FOnlineRecentPlayer interface

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("accountId", UserId);
		ONLINE_JSON_SERIALIZE("lastSeen", LastSeen);
	END_ONLINE_JSON_SERIALIZER

private:
	/** Helper to extract account data attribute */
	bool GetAccountData(const FString& AttrName, FString& OutAttrValue) const;

	/** Account ID */
	TSharedRef<const FUniqueNetId> UserId;

	/** Last seen time */
	FDateTime LastSeen;

	/** Cached account data */
	TMap<FString, FString> AccountData;
};

/**
 * Player's friends list
 */
struct FOnlineFriendsListMcp
{
	/** Name of the friends list */
	FString ListName;

	/** Friends in the list */
	TArray<TSharedRef<FOnlineFriendMcp>> Friends;
};

/** Per-user blocked players list map: UserId -> ListName -> BlockedPlayerId -> BlockedPlayer */
typedef TMap<FString, TMap<FString, TMap<FString, TSharedRef<FOnlineBlockedPlayerMcp>>>> FOnlineBlockedPlayersMcpMap;
/** Per-user friends list map: UserId -> FriendsList */
typedef TMap<FString, FOnlineFriendsListMcp> FOnlineFriendsListMcpMap;
/** Per-user recent players list map: UserId -> Namespace -> RecentPlayerId -> RecentPlayer */
typedef TMap<FString, TMap<FString, TMap<FString, TSharedRef<FOnlineRecentPlayerMcp>>>> FOnlineRecentPlayersMcpMap;

/**
 * MCP implementation of the online friends interface
 */
class FOnlineFriendsMcp : public IOnlineFriends, public FGameServiceMcp, public TSharedFromThis<FOnlineFriendsMcp, ESPMode::ThreadSafe>
{
	/** Default name for the blocked players list */
	static FString BlockedPlayersDefaultListName;

public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineFriendsMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineFriendsMcp() override {}

	//~ Begin IOnlineFriends interface
	virtual bool ReadFriendsList(int32 LocalUserNum, const FString& ListName, const FOnReadFriendsListComplete& Delegate = FOnReadFriendsListComplete()) override;
	virtual bool DeleteFriendsList(int32 LocalUserNum, const FString& ListName, const FOnDeleteFriendsListComplete& Delegate = FOnDeleteFriendsListComplete()) override;
	virtual bool GetFriendsList(int32 LocalUserNum, const FString& ListName, TArray<TSharedRef<FOnlineFriend>>& OutFriends) override;

	virtual bool SendInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName, const FOnSendInviteComplete& Delegate = FOnSendInviteComplete()) override;
	virtual bool AcceptInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName, const FOnAcceptInviteComplete& Delegate = FOnAcceptInviteComplete()) override;
	virtual bool RejectInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName) override;

	virtual TSharedPtr<FOnlineFriend> GetFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName) override;
	virtual bool DeleteFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName) override;
	virtual bool IsFriend(const FUniqueNetId& LocalUserId, const FUniqueNetId& FriendId);
	virtual bool IsFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName) override;

	virtual bool QueryRecentPlayers(const FUniqueNetId& UserId, const FString& Namespace) override;

	virtual bool GetRecentPlayers(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineRecentPlayer>>& OutRecentPlayers) override;

	virtual bool BlockPlayer(int32 LocalUserNum, const FUniqueNetId& PlayerId) override;
	virtual bool UnblockPlayer(int32 LocalUserNum, const FUniqueNetId& PlayerId) override;

	virtual bool QueryBlockedPlayers(const FUniqueNetId& UserId) override;
	virtual bool GetBlockedPlayers(const FUniqueNetId& UserId, TArray<TSharedRef<FOnlineBlockedPlayer>>& OutBlockedPlayers) override;
	virtual void DumpBlockedPlayers() const override;
	//~ End IOnlineFriends interface

	/**
	 * Checks if remote peer is blocked by local user
	 * @param LocalUserId Local user id
	 * @param PeerUserId Peer user id
	 * @return true if the peer is blocked by the local user, false otherwise
	 */
	bool IsPlayerBlocked(const FUniqueNetId& LocalUserId, const FUniqueNetId& PeerUserId) const;

	//~ Begin FGameServiceMcp interface
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus) override;

	virtual void PreUnload() override;
	//~ End FGameServiceMcp interface

private:
	/** Find (or optionally create) a friend entry for given user and friend */
	TSharedPtr<FOnlineFriendMcp> FindFriendEntry(int32 LocalUserNum, const FString& FriendId, bool bAddIfMissing = false);

	/** Update (or optionally create) a friend entry for given user and friend */
	bool UpdateFriendEntry(int32 LocalUserNum, const FString& FriendId, const FOnlineFriendMcp& FriendMcp, bool bAddIfMissing = false);

	/** Delete a friend entry for given user and friend */
	bool DeleteFriendEntry(int32 LocalUserNum, const FString& FriendId);

	/** Delete all cached friends lists for given user */
	bool DeleteFriendList(int32 LocalUserNum);


	/** Preflight request validations */
	bool ValidateBlockedPlayersRequest(const FUniqueNetId& UserId, FString& OutErrorStr) const;
	bool ValidateFriendRequest(int32 LocalUserNum, TSharedPtr<const FUniqueNetId>& OutUserId, FString& OutErrorStr) const;
	bool ValidateRecentPlayersRequest(const FUniqueNetId& UserId, FString& OutErrorStr) const;

	/** HTTP request completion handlers */
	void ReadFriendsList_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnReadFriendsListComplete Delegate);
	void DeleteFriendsList_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnDeleteFriendsListComplete Delegate);

	void SendInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnSendInviteComplete Delegate);
	void AcceptInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnAcceptInviteComplete Delegate);
	void RejectInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	void DeleteFriend_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	void QueryRecentPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	void SendBlock_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void SendUnblock_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QueryBlockedPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	/** XMPP event handlers */
	void OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginStatus);
	void OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppMessage>& XmppMessage);

private:
	/** URLs for friends operations */
	FString QueryFriendsListUrl;
	FString DeleteFriendsListUrl;
	FString SendInviteUrl;
	FString SendBlockUrl;
	FString SendUnBlockUrl;
	FString AcceptInviteUrl;
	FString RejectInviteUrl;
	FString DeleteFriendUrl;
	FString QueryRecentPlayersUrl;
	FString QueryBlockedPlayersUrl;

	/** Cached friends lists */
	FOnlineFriendsListMcpMap FriendsLists;

	/** Cached recent players lists */
	FOnlineRecentPlayersMcpMap RecentPlayersLists;

	/** Cached blocked players lists */
	FOnlineBlockedPlayersMcpMap BlockedPlayersLists;

	struct FPendingFriendOp
	{
		int32 LocalUserNum;
		FString ListName;
		FUniqueNetIdString FriendId;
	};

	struct FPendingUserRequest
	{
		FUniqueNetIdString UserId;
		FString Namespace;
	};

	/** Inflight requests */
	TMap<FHttpRequestPtr, FPendingFriendOp> FriendRequests;
	TMap<FHttpRequestPtr, FPendingUserRequest> RecentPlayerRequests;
	TMap<FHttpRequestPtr, FPendingUserRequest> BlockedPlayerRequests;

	/** Xmpp delegate handles */
	FDelegateHandle OnXmppMessageReceivedDelegateHandle;
	FDelegateHandle OnXmppLoginChangedDelegateHandle;
};
