#pragma once

#include "BaseServiceMcp.h"
#include "OnlinePartyInterface.h"
#include "OnlineSubsystemMcp.h"

enum class EMemberState
{
	Unknown,
	Pending,
	Active,
	Disconnecting,
	Removing,
	Kicking,
	Disconnected,
	Left,
	Removed,
	Kicked,
	CleanUp
};

inline const TCHAR* LexToString(EMemberState Value)
{
	switch (Value)
	{
	case EMemberState::Unknown: return TEXT("Unknown");
	case EMemberState::Pending: return TEXT("Pending");
	case EMemberState::Active: return TEXT("Active");
	case EMemberState::Disconnecting: return TEXT("Disconnecting");
	case EMemberState::Removing: return TEXT("Removing");
	case EMemberState::Kicking: return TEXT("Kicking");
	case EMemberState::Disconnected: return TEXT("Disconnected");
	case EMemberState::Left: return TEXT("Left");
	case EMemberState::Removed: return TEXT("Removed");
	case EMemberState::Kicked: return TEXT("Kicked");
	case EMemberState::CleanUp: return TEXT("CleanUp");
	}
	checkf(false, TEXT("Unhandled EMemberState %d"), static_cast<int32>(Value));
	return TEXT("");
}

enum class EMucRoomConnectionState
{
	NotConnected,
	Connecting,
	Connected,
	Disconnecting,
	Disconnected
};

inline const TCHAR* ToString(const EMucRoomConnectionState Value)
{
	switch (Value)
	{
	case EMucRoomConnectionState::NotConnected:
		{
			return TEXT("NotConnected");
		}
	case EMucRoomConnectionState::Connecting:
		{
			return TEXT("Connecting");
		}
	case EMucRoomConnectionState::Connected:
		{
			return TEXT("Connected");
		}
	case EMucRoomConnectionState::Disconnecting:
		{
			return TEXT("Disconnecting");
		}
	case EMucRoomConnectionState::Disconnected:
		{
			return TEXT("Disconnected");
		}
	}
	return TEXT("");
}

class FOnlinePartyIdMcp : public FOnlinePartyId
{
public:
	explicit FOnlinePartyIdMcp(const FString& InPartyIdString = FString())
		: PartyIdString(InPartyIdString) {}

	virtual const uint8* GetBytes() const override
	{
		return (const uint8*)PartyIdString.GetCharArray().GetData();
	}

	virtual int32 GetSize() const override
	{
		return PartyIdString.GetCharArray().GetTypeSize() * PartyIdString.GetCharArray().Num();
	}

	virtual bool IsValid() const override
	{
		return !PartyIdString.IsEmpty();
	}

	virtual FString ToString() const override
	{
		return PartyIdString;
	}

	virtual FString ToDebugString() const override
	{
		return PartyIdString;
	}

private:
	FString PartyIdString;
};

class FOnlinePartyMcpIdString /*: public FUniqueNetId*/
{
public:
	FOnlinePartyMcpIdString() : Value(TEXT("")) {}
	FOnlinePartyMcpIdString(const FString& InValue) : Value(InValue) {}

	friend uint32 GetTypeHash(const FOnlinePartyMcpIdString& A)
	{
		return ::GetTypeHash(A.Value);
	}

	bool operator ==(const FOnlinePartyMcpIdString& Other) const
	{
		return Value == Other.Value;
	}

	FString ToString() const
	{
		return Value;
	}

	FString ToDebugString() const
	{
		return Value;
	}

private:
	FString Value;
};

class FOnlinePartyMemberMcpIdString /*: public FUniqueNetId*/
{
public:
	FOnlinePartyMemberMcpIdString() : Value(TEXT("")) {}
	FOnlinePartyMemberMcpIdString(const FString& InValue) : Value(InValue) {}

	friend uint32 GetTypeHash(const FOnlinePartyMemberMcpIdString& A)
	{
		return ::GetTypeHash(A.Value);
	}

	bool operator ==(const FOnlinePartyMemberMcpIdString& Other) const
	{
		return Value == Other.Value;
	}

	FString ToString() const
	{
		return Value;
	}

	FString ToDebugString() const
	{
		return Value;
	}

private:
	FString Value;
};

class FOnlinePartyMemberMcp : public FOnlinePartyMember
{
public:
	FOnlinePartyMemberMcp(const FString& InUserId, const FString& InDisplayName, const FString& InSanitizedDisplayName, const FString& InPlatform, const FString& InXmppResource, EMemberState InMemberState);

	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& InPlatform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;

	bool GetHasReceivedPartyMemberData() const { return bHasReceivedPartyMemberData; }
	bool GetSanitizingDisplayName() const { return bIsSanitizingDisplayName; }
	FString GetPlatform() const { return Platform; }
	FString GetUnsanitizedDisplayName() const { return DisplayName; }
	FString GetXmppResource() const { return XmppResource; }

	void SetHasReceivedPartyMemberData(bool bInHasReceivedPartyMemberData) { bHasReceivedPartyMemberData = bInHasReceivedPartyMemberData; }
	void SetSanitizingDisplayName(bool bInIsSanitizingDisplayName) { bIsSanitizingDisplayName = bInIsSanitizingDisplayName; }
	void SetSanitizedDisplayName(const FString& InSanitizedDisplayName) { SanitizedDisplayName = InSanitizedDisplayName; }
	void SetXmppResource(const FString& InXmppResource) { XmppResource = InXmppResource; }

PACKAGE_SCOPE:
	TSharedRef<const FUniqueNetId> UserId;
	FString DisplayName;
	FString SanitizedDisplayName;
	bool bIsSanitizingDisplayName;
	FString Platform;
	bool bHasReceivedPartyMemberData;
	FString XmppResource;
	uint64 MemberDataChangedSyncCount;
	uint64 LocalMemberDataChangeSyncCount;
	uint64 RemoteMemberDataChangeSyncCount;
	TSharedRef<FOnlinePartyData> MemberData;
	double CreationTime;
	EMemberState MemberState;
	EMemberState MemberPreviousState;
	double ElapsedTimeSinceLastStateChange;
};

class FOnlinePartyPendingJoinRequestInfoMcp : public IOnlinePartyPendingJoinRequestInfo
{
public:
	FOnlinePartyPendingJoinRequestInfoMcp(const FUniqueNetId& InSenderId, const FString& InSenderDisplayName, const FString& InSenderPlatform, const FString& InSenderResource)
		: SenderId(MakeShared<FUniqueNetIdString>(InSenderId)),
		  SenderDisplayName(InSenderDisplayName),
		  SenderPlatform(InSenderPlatform),
		  SenderResource(InSenderResource) {}

	virtual const TSharedRef<const FUniqueNetId>& GetSenderId() const override
	{
		return SenderId;
	}

	virtual const FString& GetSenderDisplayName() const override
	{
		return SanitizedSenderDisplayName;
	}

	TSharedRef<const FUniqueNetId> SenderId;
	FString SenderDisplayName;
	FString SanitizedSenderDisplayName;
	FString SenderPlatform;
	FString SenderResource;
};

class FOnlinePartyMcp : public FOnlineParty
{
public:
	FOnlinePartyMcp(FOnlineSubsystemMcp* InMcpSubsystem, const FString& PartyIdString, FOnlinePartyTypeId InPartyTypeId)
		: FOnlineParty(MakeShared<FOnlinePartyIdMcp>(PartyIdString), InPartyTypeId),
		  McpSubsystem(InMcpSubsystem),
		  bIsConnected(false),
		  bHasMucRoom(false),
		  MucRoomConnectionState(EMucRoomConnectionState::NotConnected),
		  bHasPartyDataChanged(false),
		  PartyData(MakeShared<FOnlinePartyData>()) {}

	TSharedPtr<FOnlinePartyMemberMcp> GetLeader(bool bIncludeSanitizing = true) const;
	TSharedPtr<FOnlinePartyMemberMcp> GetMember(const FString& UserIdString, bool bIncludeSanitizing = true) const;
	TSharedPtr<FOnlinePartyMemberMcp> GetMember(const FUniqueNetId& UserId, bool bIncludeSanitizing = true) const;

	int ActiveMemberCount(bool bIncludeSanitizing) const;
	int GetMemberCount(bool bIncludeSanitizing) const;

	virtual bool CanLocalUserInvite(const FUniqueNetId& LocalUserId) const override;

	/** 
	 * Determine the next leader for the party using pseudo-random selection
	 *
	 * @return The UniqueNetId of the next leader or "Invalid" if there are no active members
	 */
	TSharedRef<const FUniqueNetId> DetermineNextLeader() const;

	FString DumpState() const;
	bool HasPendingInvite(const FUniqueNetId& UserId) const;
	virtual bool IsJoinable() const override;
	bool IsMember(const FString& UserIdString, bool bIncludeSanitizing = true) const;
	bool IsMember(const FUniqueNetId& UserId, bool bIncludeSanitizing = true) const;
	bool IsLeader(const FUniqueNetId& UserId) const;
	bool RemovePendingInvite(const FUniqueNetId& UserId);

	FORCEINLINE FString GetAccessKey() const { return AccessKey; }
	FORCEINLINE bool HasMucRoom() const { return bHasMucRoom; }

PACKAGE_SCOPE:
	FOnlineSubsystemMcp* McpSubsystem;
	FString AccessKey;
	FString RoomPassword;
	bool bIsConnected;
	bool bHasMucRoom;
	EMucRoomConnectionState MucRoomConnectionState;
	TMap<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyMemberMcp>> Members;
	TMap<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyPendingJoinRequestInfoMcp>> PendingJoinRequests;
	TArray<TSharedRef<const FUniqueNetId>> SentInviteUserIdArray;
	bool bHasPartyDataChanged;
	TSharedRef<FOnlinePartyData> PartyData;

	friend class FOnlinePartySystemMcp;
};

class FOnlinePartyJoinInfoMcp;

class FOnlinePartySystemMcp : public IOnlinePartySystem, public FBaseServiceMcp, public TSharedFromThis<FOnlinePartySystemMcp, ESPMode::ThreadSafe>
{
	static FString InvalidPresenceString;

	static FString JoinInfoDataAttributeId;
	static FString AccessKeyAttributeId;
	static FString DisplayNameAttributeId;
	static FString LeaderDisplayNameAttributeId;
	static FString LeaderUserIdAttributeId;
	static FString NotAcceptingReasonAttributeId;
	static FString PartyFlagsAttributeId;
	static FString PartyIdAttributeId;
	static FString PartyTypeIdAttributeId;

public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePartySystemMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlinePartySystemMcp() override {}

	// FBaseServiceMcp
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus) override;

	// IOnlinePartySystem
	virtual bool CreateParty(const FUniqueNetId& LocalUserId, const FOnlinePartyTypeId PartyTypeId, const FPartyConfiguration& PartyConfig, const FOnCreatePartyComplete& Delegate = FOnCreatePartyComplete()) override;
	virtual bool UpdateParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FPartyConfiguration& NewPartyConfig, bool bShouldRegenerateReservationKey = false, const FOnUpdatePartyComplete& Delegate = FOnUpdatePartyComplete()) override;
	virtual bool JoinParty(const FUniqueNetId& LocalUserId, const IOnlinePartyJoinInfo& OnlinePartyJoinInfo, const FOnJoinPartyComplete& Delegate = FOnJoinPartyComplete()) override;
	virtual bool LeaveParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnLeavePartyComplete& Delegate = FOnLeavePartyComplete()) override;
	virtual bool ApproveJoinRequest(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& RequesterId, bool bIsApproved, int32 DeniedResultCode = 0) override;
	virtual bool SendInvitation(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FPartyInvitationRecipient& Recipient, const FOnlinePartyData& ClientData = FOnlinePartyData(), const FOnSendPartyInvitationComplete& Delegate = FOnSendPartyInvitationComplete()) override;
	virtual bool AcceptInvitation(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId) override;
	virtual bool RejectInvitation(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId) override;
	virtual void ClearInvitations(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId, const FOnlinePartyId* PartyId = nullptr) override;
	virtual bool KickMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& TargetMemberId, const FOnKickPartyMemberComplete& Delegate = FOnKickPartyMemberComplete()) override;
	virtual bool PromoteMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& TargetMemberId, const FOnPromotePartyMemberComplete& Delegate = FOnPromotePartyMemberComplete()) override;
	virtual bool UpdatePartyData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnlinePartyData& PartyData) override;
	virtual bool UpdatePartyMemberData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnlinePartyData& PartyMemberData) override;
	virtual bool IsMemberLeader(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const override;
	virtual uint32 GetPartyMemberCount(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const override;
	virtual TSharedPtr<const FOnlineParty> GetParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const override;
	virtual TSharedPtr<const FOnlineParty> GetParty(const FUniqueNetId& LocalUserId, const FOnlinePartyTypeId& PartyTypeId) const override;
	virtual TSharedPtr<FOnlinePartyMember> GetPartyMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const override;
	virtual TSharedPtr<FOnlinePartyData> GetPartyData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const override;
	virtual TSharedPtr<FOnlinePartyData> GetPartyMemberData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const override;
	virtual TSharedPtr<IOnlinePartyJoinInfo> GetAdvertisedParty(const FUniqueNetId& LocalUserId, const FUniqueNetId& UserId, const FOnlinePartyTypeId PartyTypeId) const override;
	virtual bool GetJoinedParties(const FUniqueNetId& LocalUserId, TArray<TSharedRef<const FOnlinePartyId>>& OutPartyIdArray) const override;
	virtual bool GetPartyMembers(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<FOnlinePartyMember>>& OutPartyMembersArray) const override;
	virtual bool GetPendingInvites(const FUniqueNetId& LocalUserId, TArray<TSharedRef<IOnlinePartyJoinInfo>>& OutPendingInvitesArray) const override;
	virtual bool GetPendingJoinRequests(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<IOnlinePartyPendingJoinRequestInfo>>& OutPendingJoinRequestArray) const override;
	virtual bool GetPendingInvitedUsers(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<const FUniqueNetId>>& OutPendingInvitedUserArray) const override;
	virtual FString MakeJoinInfoJson(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) override;
	virtual TSharedPtr<IOnlinePartyJoinInfo> MakeJoinInfoFromJson(const FString& JoinInfoJson) override;
	virtual FString MakeTokenFromJoinInfo(const IOnlinePartyJoinInfo& JoinInfo) const override;
	virtual TSharedRef<IOnlinePartyJoinInfo> MakeJoinInfoFromToken(const FString& Token) const override;
	virtual TSharedPtr<IOnlinePartyJoinInfo> ConsumePendingCommandLineInvite() override;
	virtual void DumpPartyState() override;

	void Tick(float DeltaTime);

private:
	bool InternalCreateParty(const FUniqueNetId& LocalUserId, const FString& PartyIdString, const TSharedRef<FOnlinePartyMcp>& InPartyInfo, const FOnCreatePartyComplete& Delegate);
	bool InternalUpdateParty(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, FString& ErrorString);
	bool InternalCleanUpPartyMember(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, const FUniqueNetId& CleanUpUserId);
	bool InternalJoinParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, FOnlinePartyTypeId PartyTypeId, const FUniqueNetId& LeaderId, const FString& AccessKey, const FOnJoinPartyComplete& Delegate);
	bool InternalLeaveParty(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, const FOnLeavePartyComplete& Delegate);

	void InternalRemoveInvitesByParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId);
	void InternalRemoveInvitesBySender(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId);

	void ConvertPartyIdStringToRoomId(const FString& PartyIdString, FXmppRoomId& RoomId);
	bool ConvertRoomIdToPartyIdString(const FXmppRoomId& RoomId, FString& PartyIdString);

	void PublishPartyInfoToPresence(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo) const;
	void ClearPartyInfoFromPresence(const FUniqueNetId& LocalUserId, const FOnlinePartyMcp& PartyInfo) const;
	void ClearAllPartyInfoFromPresence(const FUniqueNetId& LocalUserId) const;

	void CheckPendingCmdLineInvite();

	TSharedPtr<const FOnlinePartyId> GetInvitePartyIdByFriendId(const FUniqueNetId& LocalUserId, const FUniqueNetId& FriendId);

	TSharedPtr<FOnlinePartyMcp> FindParty(const FString& PartyIdString) const;
	TSharedPtr<FOnlinePartyMcp> FindParty(const FOnlinePartyId& PartyId) const;

	TSharedPtr<FOnlinePartyMcp> FindPartyAndTestLeadership(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const;
	TSharedPtr<FOnlinePartyMcp> FindPartyAndTestLeadership(const FUniqueNetId& LocalUserId, const FString& PartyIdString) const;
	TSharedPtr<FOnlinePartyMcp> FindPartyAndTestMembership(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const;
	TSharedPtr<FOnlinePartyMcp> FindPartyAndTestMembership(const FUniqueNetId& LocalUserId, const FString& PartyIdString) const;

	bool GetPartyInfoAndMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing);
	bool GetPartyInfoAndMember(const FString& LocalUserIdString, const FString& PartyIdString, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing);
	bool GetPartyInfoAndMember(const FUniqueNetId& LocalUserId, const FString& PartyIdString, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing);

	static TSharedRef<FOnlinePartyJoinInfoMcp> InternalMakeJoinInfoFromToken(const FString& Token);

	void ConvertMemberJidToUserId(FString& UserIdString, const FXmppUserJid& MemberJid) const;
	void ConvertMemberJidToUserId(FString& DisplayName, FString& UserIdString, const FXmppUserJid& MemberJid) const;

	template <typename TPendingOpType>
	void DumpPendingOps(const TMap<FString, TPendingOpType>& PendingOpsMap) const;

	template <typename TXmppMessage>
	bool SendXmppMessageToParty(const FUniqueNetId& LocalUserId, const FOnlinePartyMcp& PartyInfo, const TXmppMessage& Message, bool bShouldExcludeSelf, const FUniqueNetId& SpecificUserToExclude);

	template <typename TXmppMessage>
	bool SendXmppMessage(const FUniqueNetId& LocalUserId, const FUniqueNetId& RecipientId, const TXmppMessage& Message, const FString& XmppResource);

	bool HandleXmppMessage(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyMessageBase& Message);
	void HandleSanitizedInvitation(bool bSuccess, const FString& SanitizedDisplayName, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<const FUniqueNetId> SenderUserId, FXmppUserJid SenderUserJid, struct FPartyInvitationMessageMcp Message);
	void HandleSanitizedJoinRequest(bool bSuccess, const FString& SanitizedDisplayName, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<const FUniqueNetId> SenderUserId, FXmppUserJid SenderUserJid, struct FPartyJoinRequestMessageMcp Message);
	void HandleSanitizedPartyMemberArray(bool bSuccess, const TArray<FString>& SanitizedDisplayNames, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<FOnlinePartyMcp> PartyInfo, TArray<TSharedRef<FOnlinePartyMemberMcp>> Members);

	void OnPartyJoinRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinRequestMessageMcp& Message, bool bSanitized);
	void OnPartyJoinRequestApprovedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinRequestApprovedMessageMcp& Message);
	void OnPartyJoinRequestRejectedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyJoinRequestRejectedMessageMcp& Message);
	void OnPartyJoinAcknowledgedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinAcknowledgedMessageMcp& Message);
	void OnPartyJoinAcknowledgedResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyJoinAcknowledgedResponseMessageMcp& Message);
	void OnPartyInvitationMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyInvitationMessageMcp& Message, bool bSanitized);
	void OnPartyInvitationResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyInvitationResponseMessageMcp& Message);
	void OnPartyLeaveRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyLeaveRequestMessageMcp& Message);
	void OnPartyLeaveRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyLeaveRequestResponseMessageMcp& Message);
	void OnPartyMemberPromoteRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromoteRequestMessageMcp& Message);
	void OnPartyMemberPromoteRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromoteRequestResponseMessageMcp& Message);
	void OnPartyMemberKickRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberKickRequestMessageMcp& Message);
	void OnPartyMemberKickRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberKickRequestResponseMessageMcp& Message);
	void OnPartyMemberJoinedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberJoinedMessageMcp& Message);
	void OnPartyMemberExitedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberExitedMessageMcp& Message);
	void OnPartyMemberPromotedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromotedMessageMcp& Message);
	void OnPartyUpdatePartyConfigurationMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyUpdatePartyConfigurationMessageMcp& Message);
	void OnPartyDataMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyDataMessageMcp& Message);
	void OnPartyMemberDataMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberDataMessageMcp& Message);

	void OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppMessage>& XmppMessage);
	void OnXmppJoinRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FString& RoomId, const FString& Error);
	void OnXmppRoomMemberExit(const TSharedRef<IXmppConnection>& Connection, const FString& RoomId, const FXmppUserJid& MemberJid);
	void OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState);

private:
	FDelegateHandle OnXmppCreateRoomDelegateHandle;
	FDelegateHandle OnXmppJoinPublicRoomDelegateHandle;
	FDelegateHandle OnXmppJoinPrivateRoomDelegateHandle;
	FDelegateHandle OnXmppRoomMemberExitDelegateHandle;
	FDelegateHandle OnXmppMessageReceivedDelegateHandle;
	FDelegateHandle OnXmppLoginChangedDelegateHandle;

	class FInviteArray
	{
	public:
		void Add(const TSharedRef<FOnlinePartyJoinInfoMcp>& JoinInfo);
		TSharedPtr<FOnlinePartyJoinInfoMcp> FindBySourceId(const FUniqueNetId& SourceId) const;
		TSharedPtr<FOnlinePartyJoinInfoMcp> FindBySourceIdAndPartyId(const FUniqueNetId& SourceId, const FString& PartyIdString) const;
		int Remove(const TSharedRef<FOnlinePartyJoinInfoMcp>& JoinInfo);
		int RemoveBySourceId(const FUniqueNetId& SourceId);
		int RemoveByPartyId(const FOnlinePartyId& PartyId);

	PACKAGE_SCOPE:
		TArray<TSharedRef<FOnlinePartyJoinInfoMcp>> Invites;
	};

	template <typename TCompletionDelegate>
	struct FPendingPartyOp
	{
		double StartTime;
		double RunningTime;
		TSharedRef<const FUniqueNetId> LocalUserId;
		TSharedRef<const FOnlinePartyId> PartyId;
		TCompletionDelegate CompletionDelegate;

		FPendingPartyOp(const TSharedRef<const FUniqueNetId>& InLocalUserId, const TSharedRef<const FOnlinePartyId>& InPartyId, const TCompletionDelegate& InDelegate)
			: StartTime(FPlatformTime::Seconds()),
			  RunningTime(0.0),
			  LocalUserId(InLocalUserId),
			  PartyId(InPartyId),
			  CompletionDelegate(InDelegate) {}
	};

	struct FPendingJoinOp : FPendingPartyOp<FOnJoinPartyComplete>
	{
		TSharedRef<const FUniqueNetId> LeaderId;
		FString AccessKey;
		int32 NumRedirectsAttempted;

		FPendingJoinOp(const TSharedRef<const FUniqueNetId>& InLocalUserId, const TSharedRef<const FOnlinePartyId>& InPartyId, const FOnJoinPartyComplete& InDelegate)
			: FPendingPartyOp(InLocalUserId, InPartyId, InDelegate),
			  LeaderId(MakeShared<FUniqueNetIdString>()),
			  NumRedirectsAttempted(0) {}
	};

	struct FPendingPromotionOp : FPendingPartyOp<FOnPromotePartyMemberComplete>
	{
		TSharedRef<const FUniqueNetId> NewLeaderId;

		FPendingPromotionOp(const TSharedRef<const FUniqueNetId>& InLocalUserId, const TSharedRef<const FOnlinePartyId>& InPartyId, const FOnPromotePartyMemberComplete& InDelegate)
			: FPendingPartyOp(InLocalUserId, InPartyId, InDelegate),
			  NewLeaderId(MakeShared<FUniqueNetIdString>()) {}
	};

	struct FUserData {};

	TMap<FOnlinePartyMcpIdString, TSharedRef<FOnlinePartyMcp>> PartyIdToPartyMap;
	TMap<FString, TSharedRef<FOnlinePartyMcp>> DisconnectedPartyIdToPartyMap;
	TMap<FString, FInviteArray> PendingInvites;

	float PendingCreateResponseTimeout;
	float PendingJoinResponseTimeout;
	float PendingLeaveResponseTimeout;
	float PendingKickResponseTimeout;
	float PendingJoinRequestTimeout;
	float DisconnectingToDisconnectedTimeout;

	bool bSuppressJoinDelegates;

	TMap<FString, FPendingPartyOp<FOnCreatePartyComplete>> PendingCreateOps;
	TMap<FString, FPendingJoinOp> PendingJoinOps;
	TMap<FString, FPendingPartyOp<FOnLeavePartyComplete>> PendingLeaveOps;
	TMap<FString, TMap<FString, FPendingPartyOp<FOnKickPartyMemberComplete>>> PendingKickOps;
	TMap<FString, FPendingPromotionOp> PendingPromoteOps;

	bool bHasCommandLineInviteBeenExternallyConsumed;
	bool bHasCommandLineInviteBeenInternallyConsumed;

	TSharedPtr<FOnlinePartyJoinInfoMcp> CommandLineInvite;
	TMap<FString, TSharedRef<FUserData>> LocalUserDataMap;
};
