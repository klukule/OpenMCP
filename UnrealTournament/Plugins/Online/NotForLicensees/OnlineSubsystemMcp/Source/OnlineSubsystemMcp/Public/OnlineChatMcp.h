#pragma once

#include "BaseServiceMcp.h"
#include "CoreOnline.h"
#include "OnlineChatInterface.h"
#include "XmppMultiUserChat.h"

class FChatMessageMcp;

/**
 * MCP implementation of chat room member
 */
class FChatRoomMemberMcp : public FChatRoomMember
{
public:
	static int MaxPendingSanitizationMessagesLength;

	FChatRoomMemberMcp(const FXmppChatMember& InXmppChatMember)
		: XmppChatMember(InXmppChatMember),
		  UserId(MakeShared<FUniqueNetIdString>()),
		  Nickname(TEXT("unknown"))
	{
		FString UserIdStr;
		ParseMemberJid(Nickname, UserIdStr, Resource, XmppChatMember.MemberJid);
		UserId = MakeShared<FUniqueNetIdString>(UserIdStr);
		bSanitizingNickname = false;
	}

	//~ Begin FChatRoomMember interface
	virtual const TSharedRef<const FUniqueNetId>& GetUserId() const override { return UserId; }
	virtual const FString& GetNickname() const override { return SanitizedNickname.IsEmpty() ? Nickname : SanitizedNickname; }
	//~ End FChatRoomMember interface

	/**
	 * Parse a member JID into its components
	 * @param OutNickname Output nickname
	 * @param OutUserId Output user ID
	 * @param OutResource Output resource
	 * @param MemberJid Member JID to parse
	 */
	static void ParseMemberJid(FString& OutNickname, FString& OutUserId, FString& OutResource, const FXmppUserJid& MemberJid);

	/**
	 * Build a member JID string from its components
	 * @param Nickname Member nickname
	 * @param UserId Member user ID
	 * @param Resource Member resource
	 * @return Member JID string
	 */
	static FString BuildMemberJid(const FString& Nickname, const FString& UserId, const FString& Resource);

	/** Get state of the member for debugging */
	FString ToDebugString() const;

	/** XMPP chat member */
	FXmppChatMember XmppChatMember;

	/** Member user ID */
	TSharedRef<const FUniqueNetId> UserId;

	/** Member nickname */
	FString Nickname;

	/** Sanitized member nickname */
	FString SanitizedNickname;

	/** Whether the member's nickname is being sanitized */
	bool bSanitizingNickname;

	/** XMPP resource */
	FString Resource;

	/** Messages pending delivery during nickname sanitization */
	TArray<TSharedRef<FChatMessageMcp>> PendingMessages;
};

/**
 * MCP implementation of chat message
 */
class FChatMessageMcp : public FChatMessage
{
public:
	FChatMessageMcp(const FXmppChatMessage& InXmppChatMessage, bool bInPrivate)
		: XmppChatMessage(InXmppChatMessage),
		  UserId(MakeShared<FUniqueNetIdString>()),
		  Nickname(TEXT("unknown")),
		  bIsPrivate(bInPrivate)
	{
		if (bInPrivate)
		{
			UserId = MakeShared<FUniqueNetIdString>(XmppChatMessage.FromJid.Id);
		}
		else
		{
			FString UserIdStr;
			FString Resource;
			FChatRoomMemberMcp::ParseMemberJid(Nickname, UserIdStr, Resource, XmppChatMessage.FromJid);
			UserId = MakeShared<FUniqueNetIdString>(UserIdStr);
		}
	}

	//~ Begin FChatMessage interface
	virtual const TSharedRef<const FUniqueNetId>& GetUserId() const override { return UserId; }
	virtual const FString& GetNickname() const override { return Nickname; }
	virtual const FString& GetBody() const override { return XmppChatMessage.Body; }
	virtual const FDateTime& GetTimestamp() const override { return XmppChatMessage.Timestamp; }
	//~ End FChatMessage interface

	FORCEINLINE void SetNickname(const FString& InNickname) { Nickname = InNickname; }

private:
	/** XMPP chat message */
	FXmppChatMessage XmppChatMessage;

	/** Message sender user ID */
	TSharedRef<const FUniqueNetId> UserId;

	/** Message sender nickname */
	FString Nickname;

	/** Whether the message has been sent in private chat */
	bool bIsPrivate;
};

/**
 * MCP implementation of chat room info
 */
class FChatRoomInfoMcp : public FChatRoomInfo
{
public:
	FChatRoomInfoMcp() :
		OwnerId(MakeShared<FUniqueNetIdString>())
	{
		bIsJoined = false;
	}

	FChatRoomInfoMcp(const FXmppRoomInfo& InXmppRoomInfo)
		: XmppRoomInfo(InXmppRoomInfo),
		  OwnerId(MakeShared<FUniqueNetIdString>(InXmppRoomInfo.OwnerId))
	{
		bIsJoined = false;
	}

	//~ Begin FChatRoomInfo interface
	virtual const FChatRoomId& GetRoomId() const override { return XmppRoomInfo.Id; }
	virtual const TSharedRef<const FUniqueNetId>& GetOwnerId() const override { return OwnerId; }
	virtual const FString& GetSubject() const override { return XmppRoomInfo.Subject; }
	virtual bool IsPrivate() const override { return XmppRoomInfo.bIsPrivate; }
	virtual bool IsJoined() const override { return bIsJoined; }
	virtual const FChatRoomConfig& GetRoomConfig() const override { return RoomConfig; }

	virtual FString ToDebugString() const override;
	//~ End FChatRoomInfo interface

	FChatRoomInfoMcp& operator =(FChatRoomInfoMcp&&) = default;

	/** XMPP room info */
	FXmppRoomInfo XmppRoomInfo;

	/** Chat room configuration */
	FChatRoomConfig RoomConfig;

	/** Owner user ID */
	TSharedRef<const FUniqueNetId> OwnerId;

	/** Whether the local user has joined the room */
	bool bIsJoined;
};

/**
 * Chat room representation for MCP
 */
class FChatRoomMcp
{
public:
	static int MaxMessageHistoryLength;

	FChatRoomMcp();

	/**
	 * Add or update an XMPP member in the room
	 * @param XmppMember XMPP member info
	 * @param bNeedsSanitization Whether the member's nickname needs sanitization
	 * @return MCP representation of the member
	 */
	TSharedRef<FChatRoomMemberMcp> UpdateXmppMember(const FXmppChatMember& XmppMember, bool& bNeedsSanitization);

	/**
	 * Add an XMPP message to the room's message history
	 * @param XmppMessage XMPP message info
	 * @return MCP representation of the message
	 */
	TSharedRef<FChatMessageMcp> AddXmppMessage(const FXmppChatMessage& XmppMessage)
	{
		TSharedRef<FChatMessageMcp> NewMessage = MakeShared<FChatMessageMcp>(XmppMessage, false);
		LastMessages.Add(NewMessage);

		if (LastMessages.Num() > MaxMessageHistoryLength)
		{
			LastMessages.RemoveAt(0);
		}
		return NewMessage;
	}

	/** Get debug representation of the chat room */
	FString ToDebugString() const;

	/** Chat room info */
	TSharedRef<FChatRoomInfoMcp> RoomInfo;

	/** Chat room members (UserId -> Member) */
	TMap<FString, TSharedRef<FChatRoomMemberMcp>> Members;

	/** Chat room message history */
	TArray<TSharedRef<FChatMessageMcp>> LastMessages;
};

/**
 * Parameters used to join specific chat room
 */
class FOnlineChatMcpJoin
{
public:
	/** Chat room ID */
	FChatRoomId RoomId;

	/** User nickname */
	FString Nickname;

	/** Chat room configuration */
	FChatRoomConfig ChatRoomConfig;

	/** Get debug representation of the join parameters */
	FString ToDebugString() const
	{
		return FString::Printf(TEXT("Id: %s Name: %s bPriv: %d Pass: %s"), *RoomId, *Nickname, ChatRoomConfig.bPasswordRequired, *ChatRoomConfig.Password);
	}
};

/**
 * Implementation of the online chat interface for MCP
 */
class FOnlineChatMcp : public IOnlineChat, public FBaseServiceMcp, public TSharedFromThis<FOnlineChatMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineChatMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineChatMcp() override {}

	//~ Begin IOnlineChat interface
	virtual bool CreateRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig) override;
	virtual bool ConfigureRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FChatRoomConfig& ChatRoomConfig) override;
	virtual bool JoinPublicRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig) override;
	virtual bool JoinPrivateRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig) override;
	virtual bool ExitRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId) override;
	virtual bool SendRoomChat(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& MsgBody) override;
	virtual bool SendPrivateChat(const FUniqueNetId& UserId, const FUniqueNetId& RecipientId, const FString& MsgBody) override;
	virtual bool IsChatAllowed(const FUniqueNetId& UserId, const FUniqueNetId& RecipientId) const override;
	virtual void GetJoinedRooms(const FUniqueNetId& UserId, TArray<FChatRoomId>& OutRooms) override;
	virtual TSharedPtr<FChatRoomInfo> GetRoomInfo(const FUniqueNetId& UserId, const FChatRoomId& RoomId) override;
	virtual bool GetMembers(const FUniqueNetId& UserId, const FChatRoomId& RoomId, TArray<TSharedRef<FChatRoomMember>>& OutMembers) override;
	virtual TSharedPtr<FChatRoomMember> GetMember(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FUniqueNetId& MemberId) override;
	virtual bool GetLastMessages(const FUniqueNetId& UserId, const FChatRoomId& RoomId, int32 NumMessages, TArray<TSharedRef<FChatMessage>>& OutMessages) override;
	virtual void DumpChatState() const override;
	//~ End IOnlineChat interface

	//~ Begin FBaseServiceMcp interface
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;
	//~ End FBaseServiceMcp interface

private:
	/** Sanitization callbacks */
	void HandleChatRoomMemberNameSanitized(bool bSuccess, const FString& SanitizedNickname, FString UserIdString, FChatRoomId RoomId, TSharedRef<FChatRoomMemberMcp> Member, FString Nickname);
	void HandlePrivateMessageNameSanitized(bool bSuccess, const FString& SanitizedNickname, FString Nickname);

	/** Xmpp events */
	void OnXmppExitRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error);
	void OnXmppJoinPrivateRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error);
	void OnXmppJoinPublicRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error);
	void OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState);
	void OnXmppPrivateChatReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& FromJid, const TSharedRef<FXmppChatMessage>& XmppChatMsg);
	void OnXmppRoomChatReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid, const TSharedRef<FXmppChatMessage>& XmppChatMsg);
	void OnXmppRoomConfigured(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error);
	void OnXmppRoomCreated(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error);
	void OnXmppRoomMemberChanged(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid);
	void OnXmppRoomMemberExit(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid);
	void OnXmppRoomMemberJoin(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid);

	/** Update cached room info from XMPP */
	void UpdateCachedXmppRoom(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId);

	/** Sanitize room member nickname */
	void SanitizeRoomMember(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const TSharedRef<FChatRoomMemberMcp>& Member);

	/** Check if user can receive message from the sender */
	bool CanReceivePrivateMessageFromUser(const FUniqueNetId& UserId, const FXmppUserJid& SenderJid) const;

	/** Get recipient JID or alternative JID for current app if necessary */
	FXmppUserJid GetChatRecipientJid(const FUniqueNetId& RecipientId) const;

	bool bPastInitialLogin;

	/** Platforms on which chat is restricted */
	TArray<FString> RestrictedPlatforms;

	/** Whether chat is restricted to the same app/game only */
	bool bRestrictedGameOnly;

	/** The platform of the local user */
	FString OwnersPlatform;

	/** Whether the local user is on a restricted platform (e.g. console) */
	bool bOwnerOnRestrictedPlatform;

	/** XMPP delegate handles */
	FDelegateHandle OnXmppPrivateChatReceivedDelegateHandle;
	FDelegateHandle OnXmppRoomCreatedDelegateHandle;
	FDelegateHandle OnXmppRoomConfiguredDelegateHandle;
	FDelegateHandle OnXmppJoinPublicRoomDelegateHandle;
	FDelegateHandle OnXmppJoinPrivateRoomDelegateHandle;
	FDelegateHandle OnXmppExitRoomDelegateHandle;
	FDelegateHandle OnXmppRoomMemberJoinDelegateHandle;
	FDelegateHandle OnXmppRoomMemberExitDelegateHandle;
	FDelegateHandle OnXmppRoomMemberChangedDelegateHandle;
	FDelegateHandle OnXmppRoomChatReceivedDelegateHandle;
	FDelegateHandle OnXmppLoginChangedDelegateHandle;

	/** UserId -> RoomId -> ChatRoomMcp mapping */
	TMap<FString, TMap<FChatRoomId, FChatRoomMcp>> CachedRooms;
	/** UserId -> RoomId -> Join info mapping */
	TMap<FString, TMap<FChatRoomId, FOnlineChatMcpJoin>> RoomJoins;

	struct FSanitizedPrivateMessageNickname
	{
		FString SanitizedName;
		TMap<FString, TArray<TSharedRef<FChatMessageMcp>>> PendingMessages;
		double LastMessageReceivedTime;
	};

	TMap<FString, FSanitizedPrivateMessageNickname> SanitizingPrivateMessages;
};
