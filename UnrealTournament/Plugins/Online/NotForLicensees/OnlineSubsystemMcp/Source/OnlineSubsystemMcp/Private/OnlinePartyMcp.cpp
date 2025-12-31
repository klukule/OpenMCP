#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlinePartyMcp.h"

#define ONLINE_JSON_SERIALIZE_NETID(PropName, PropValue) ONLINE_JSON_SERIALIZE(PropName, ((FUniqueNetIdString&)(*PropValue)).UniqueNetIdStr)

namespace OSSConsoleVariables
{
	// CVars
	TAutoConsoleVariable<int32> CVarUsePartyMemberJidResource(
		TEXT("OSS.UsePartyMemberJidResource"),
		1,
		TEXT("Only send party messages to the jid that member used when joining party\n1 Enables. 0 disables."),
		ECVF_Default);


	TAutoConsoleVariable<int32> CVarUseDirtyOptimization(
		TEXT("OSS.UseDirtyOptimization"),
		1,
		TEXT("Enables optimization that only sends dirty fields\n1 Enables. 0 disables."),
		ECVF_Default);
}

enum class EJoinRequestRejectionType
{
	Unknown,
	Rejected,
	BadKey,
	NoSpace,
	NotLeader,
	NotMember,
	AlreadyPending,
	AlreadyMember,
	BadBuild,
	BadAppId
};

enum class EMemberActionRequestResult
{
	UnknownServiceFailure,
	UnknownParty,
	NotMember,
	NotLeader,
	TargetNotMember,
	Success
};

class FOnlinePartyJoinInfoData : public FOnlineJsonSerializable
{
public:
	FOnlinePartyJoinInfoData()
		: SourceId(MakeShared<FUniqueNetIdString>()),
		  PartyId(MakeShared<FOnlinePartyIdMcp>()),
		  PartyTypeId(0),
		  LeaderId(MakeShared<FUniqueNetIdString>()),
		  NotAcceptingReason(0)
	{
		PartyFlags.Placeholder = 0;
	}

	FOnlinePartyJoinInfoData(const FUniqueNetId& InSourceId, const FString& InAppId, const FString& InBuildId, const FOnlinePartyMcp& InParty)
		: SourceId(MakeShared<FUniqueNetIdString>(InSourceId.ToString())),
		  PartyId(MakeShared<FOnlinePartyIdMcp>(InParty.PartyId->ToString())),
		  LeaderId(MakeShared<FUniqueNetIdString>(InParty.LeaderId->ToString()))
	{
		PartyTypeId = InParty.PartyTypeId.GetValue();
		Key = InParty.GetAccessKey();
		AppId = InAppId;
		BuildId = InBuildId;
		NotAcceptingReason = InParty.Config->NotAcceptingMembersReason;
		SourceDisplayName = InParty.GetMember(InSourceId)->GetDisplayName();
		LeaderDisplayName = InParty.GetLeader()->GetDisplayName();
		PartyFlags.Placeholder = 0;
		PartyFlags.HasPassword = !InParty.Config->Password.IsEmpty() ? 1 : 0;
		PartyFlags.IsAcceptingMembers = InParty.Config->bIsAcceptingMembers ? 1 : 0;
		PartyFlags.IsPartyOfOne = InParty.GetMemberCount(true) <= 1 ? 1 : 0;
	}

	FOnlinePartyJoinInfoData(const FUniqueNetId& InSourceId, FString InSourceDisplayName, const FOnlinePartyId& InPartyId, FOnlinePartyTypeId InPartyTypeId, const FUniqueNetId& InLeaderId, FString InLeaderDisplayName, const FString& InKey, const FString& InAppId, const FString& InBuildId, bool bInHasPassword, bool bInIsAcceptingMembers, bool bInIsPartyOfOne, int32 InNotAcceptingReason)
		: SourceId(MakeShared<FUniqueNetIdString>(InSourceId.ToString())),
		  SourceDisplayName(InSourceDisplayName),
		  PartyId(MakeShared<FOnlinePartyIdMcp>(InPartyId.ToString())),
		  PartyTypeId(InPartyTypeId.GetValue()),
		  LeaderId(MakeShared<FUniqueNetIdString>(InLeaderId.ToString())),
		  LeaderDisplayName(InLeaderDisplayName),
		  Key(InKey),
		  AppId(InAppId),
		  BuildId(InBuildId),
		  NotAcceptingReason(InNotAcceptingReason)
	{
		PartyFlags.HasPassword = bInHasPassword ? 1 : 0;
		PartyFlags.IsAcceptingMembers = bInIsAcceptingMembers ? 1 : 0;
		PartyFlags.IsPartyOfOne = bInIsPartyOfOne ? 1 : 0;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_NETID("sourceId", SourceId);
		ONLINE_JSON_SERIALIZE("sourceDisplayName", SourceDisplayName);
		ONLINE_JSON_SERIALIZE_NETID("partyId", PartyId);
		ONLINE_JSON_SERIALIZE("partyTypeId", PartyTypeId);
		ONLINE_JSON_SERIALIZE_NETID("leaderId", LeaderId);
		ONLINE_JSON_SERIALIZE("leaderDisplayName", LeaderDisplayName);
		ONLINE_JSON_SERIALIZE("key", Key);
		ONLINE_JSON_SERIALIZE("appId", AppId);
		ONLINE_JSON_SERIALIZE("buildId", BuildId);
		ONLINE_JSON_SERIALIZE("partyFlags", PartyFlags.Placeholder);
		ONLINE_JSON_SERIALIZE("notAcceptingReason", NotAcceptingReason);
	END_ONLINE_JSON_SERIALIZER

	// private:
	TSharedRef<FUniqueNetIdString> SourceId;
	FString SourceDisplayName;
	TSharedRef<FOnlinePartyIdMcp> PartyId;
	FOnlinePartyTypeId::TInternalType PartyTypeId;
	TSharedRef<FUniqueNetIdString> LeaderId;
	FString LeaderDisplayName;
	FString Key;
	FString AppId;
	FString BuildId;

	union FPartyFlags
	{
		struct
		{
			uint32 HasPassword : 1;
			uint32 IsAcceptingMembers : 1;
			uint32 IsPartyOfOne : 1;
		};

		uint32 Placeholder;
	};

	FPartyFlags PartyFlags;
	uint32 NotAcceptingReason;
};

struct FPartyMessageBase : FOnlineJsonSerializable
{
	FString PartyId;

	FPartyMessageBase(const FString& InPartyId)
		: PartyId(InPartyId) {}

	virtual const FString Type() const = 0;

	virtual bool IsValid() const
	{
		return !PartyId.IsEmpty();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("partyId", PartyId);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyJoinRequestMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyJoinRequestMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString AppId;
	FString BuildId;
	FString DisplayName;
	FString Platform;
	FString AccessKey;

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && !AppId.IsEmpty() && !BuildId.IsEmpty() && !DisplayName.IsEmpty() && !AccessKey.IsEmpty();
	}

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("displayName", DisplayName);
		ONLINE_JSON_SERIALIZE("platform", Platform);
		ONLINE_JSON_SERIALIZE("accessKey", AccessKey);
		ONLINE_JSON_SERIALIZE("appid", AppId);
		ONLINE_JSON_SERIALIZE("buildid", BuildId);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberPromotedMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberPromotedMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString PromotedMemberUserId;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("promotedMemberUserId", PromotedMemberUserId);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyInvitationMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyInvitationMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	uint32 PartyTypeId = 0;
	FString DisplayName;
	FString Platform;
	FString LeaderUserId;
	FString LeaderDisplayName;
	FString AccessKey;
	FString AppId;
	FString BuildId;
	FString ClientData;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && PartyTypeId != 0 && !DisplayName.IsEmpty() && !AccessKey.IsEmpty();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("partyTypeId", PartyTypeId);
		ONLINE_JSON_SERIALIZE("displayName", DisplayName);
		ONLINE_JSON_SERIALIZE("platform", Platform);
		ONLINE_JSON_SERIALIZE("leaderUserId", LeaderUserId);
		ONLINE_JSON_SERIALIZE("leaderDisplayName", LeaderDisplayName);
		ONLINE_JSON_SERIALIZE("accessKey", AccessKey);
		ONLINE_JSON_SERIALIZE("appId", AppId);
		ONLINE_JSON_SERIALIZE("buildId", BuildId);
		ONLINE_JSON_SERIALIZE("clientData", ClientData);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyConfigMessageBase : FPartyMessageBase
{
	FPartyConfigMessageBase(const FString& InPartyId)
		: FPartyMessageBase(InPartyId)
	{
		Password = FString();
		AccessKey = FString();
		ClientData = FString();
		PresencePermissions.PlaceholderValue = 0;
		InvitePermissions.PlaceholderValue = 0;
		PartyFlags.Placeholder = 0;
		NotAcceptingMembersReason = 0;
		MaxMembers = 0;
	}

	FPartyConfigMessageBase(const FOnlinePartyMcp& Value)
		: FPartyMessageBase(Value.PartyId->ToString())
	{
		PresencePermissions.PlaceholderValue = 0;
		InvitePermissions.PlaceholderValue = 0;
		PartyFlags.Placeholder = 0;

		PresencePermissions.EnumValue = Value.Config->PresencePermissions;
		InvitePermissions.EnumValue = Value.Config->InvitePermissions;
		PartyFlags.ShouldRemoveOnDisconnection = Value.Config->bShouldRemoveOnDisconnection ? 1 : 0;
		PartyFlags.IsAcceptingMembers = Value.Config->bIsAcceptingMembers ? 1 : 0;
		PartyFlags.HasChatEnabled = Value.Config->bChatEnabled ? 1 : 0;
		PartyFlags.HasMucRoom = Value.HasMucRoom() ? 1 : 0;
		NotAcceptingMembersReason = Value.Config->NotAcceptingMembersReason;
		MaxMembers = Value.Config->MaxMembers;
		Password = Value.Config->Password;
		AccessKey = Value.GetAccessKey();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("presencePermissions", PresencePermissions.PlaceholderValue);
		ONLINE_JSON_SERIALIZE("invitePermissions", InvitePermissions.PlaceholderValue);
		ONLINE_JSON_SERIALIZE("partyFlags", PartyFlags.Placeholder);
		ONLINE_JSON_SERIALIZE("notAcceptingMembersReason", NotAcceptingMembersReason);
		ONLINE_JSON_SERIALIZE("maxMembers", MaxMembers);
		ONLINE_JSON_SERIALIZE("password", Password);
		ONLINE_JSON_SERIALIZE("accessKey", AccessKey);
		ONLINE_JSON_SERIALIZE("clientData", ClientData);
	END_ONLINE_JSON_SERIALIZER

PACKAGE_SCOPE:
	union
	{
		PartySystemPermissions::EPresencePermissions EnumValue;
		uint32 PlaceholderValue;
	} PresencePermissions;

	union
	{
		PartySystemPermissions::EInvitePermissions EnumValue;
		uint32 PlaceholderValue;
	} InvitePermissions;

	union
	{
		struct
		{
			uint32 ShouldRemoveOnDisconnection : 1;
			uint32 IsAcceptingMembers : 1;
			uint32 HasChatEnabled : 1;
			uint32 HasMucRoom : 1;
		};

		uint32 Placeholder;
	} PartyFlags;

	int32 NotAcceptingMembersReason;
	uint32 MaxMembers;
	FString Password;
	FString AccessKey;
	FString ClientData;
};

struct FPartyJoinRequestApprovedMessageMcp : FPartyConfigMessageBase
{
	static const FString TypeString;

	FPartyJoinRequestApprovedMessageMcp(const FString& InPartyId)
		: FPartyConfigMessageBase(InPartyId) {}

	FPartyJoinRequestApprovedMessageMcp(const FOnlinePartyMcp& Value)
		: FPartyConfigMessageBase(Value) {}

	TArray<FString> MemberUserIdArray;
	TArray<FString> MemberDisplayNameArray;
	TArray<FString> MemberPlatformArray;
	TArray<FString> MemberXmppResourceArray;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyConfigMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE_ARRAY("memberUserIdArray", MemberUserIdArray);
		ONLINE_JSON_SERIALIZE_ARRAY("memberDisplayNameArray", MemberDisplayNameArray);
		ONLINE_JSON_SERIALIZE_ARRAY("memberPlatformArray", MemberPlatformArray);
		ONLINE_JSON_SERIALIZE_ARRAY("memberXmppResourceArray", MemberXmppResourceArray);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyJoinRequestRejectedMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyJoinRequestRejectedMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId)
	{
		RejectionType.PlaceholderValue = 0;
	}

	union
	{
		EJoinRequestRejectionType EnumValue;
		int32 PlaceholderValue;
	} RejectionType;

	FString RejectionParam;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && (RejectionType.EnumValue != EJoinRequestRejectionType::Rejected && RejectionType.EnumValue != EJoinRequestRejectionType::NotLeader || !RejectionParam.IsEmpty());
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("rejectionType", RejectionType.PlaceholderValue);
		ONLINE_JSON_SERIALIZE("resultParam", RejectionParam);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyUpdatePartyConfigurationMessageMcp : FPartyConfigMessageBase
{
	static const FString TypeString;

	FPartyUpdatePartyConfigurationMessageMcp(const FString& InPartyId)
		: FPartyConfigMessageBase(InPartyId) {}

	FPartyUpdatePartyConfigurationMessageMcp(const FOnlinePartyMcp& Value)
		: FPartyConfigMessageBase(Value) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyConfigMessageBase::Serialize(Serializer, true);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyDataMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyDataMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && !Payload.IsEmpty();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("payload", Payload);
	END_ONLINE_JSON_SERIALIZER

	FString Payload;
};

struct FPartyMemberDataMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberDataMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && !Payload.IsEmpty();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("payload", Payload);
	END_ONLINE_JSON_SERIALIZER

	FString Payload;
};

struct FPartyJoinAcknowledgedMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyJoinAcknowledgedMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}
};

struct FPartyJoinAcknowledgedResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyJoinAcknowledgedResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}
};

struct FPartyLeaveRequestMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyLeaveRequestMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	virtual const FString Type() const override
	{
		return TypeString;
	}
};

struct FPartyLeaveRequestResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyLeaveRequestResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId),
		  bSuccess(false) {}

	bool bSuccess;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("success", bSuccess);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberPromoteRequestMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberPromoteRequestMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString ActionTargetUserId;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("actionTargetUserId", ActionTargetUserId);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberPromoteRequestResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberPromoteRequestResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString ActionTargetUserId;

	union
	{
		EMemberActionRequestResult EnumValue;
		int32 PlaceholderValue;
	} MemberActionRequestResult;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("actionTargetUserId", ActionTargetUserId);
		ONLINE_JSON_SERIALIZE("memberActionRequestResult", MemberActionRequestResult.PlaceholderValue);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberKickRequestMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberKickRequestMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString ActionTargetUserId;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("actionTargetUserId", ActionTargetUserId);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberKickRequestResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberKickRequestResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId)
	{
		MemberActionRequestResult.PlaceholderValue = 0;
	}

	FString ActionTargetUserId;

	union
	{
		EMemberActionRequestResult EnumValue;
		int32 PlaceholderValue;
	} MemberActionRequestResult;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("actionTargetUserId", ActionTargetUserId);
		ONLINE_JSON_SERIALIZE("memberActionRequestResult", MemberActionRequestResult.PlaceholderValue);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberJoinedMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberJoinedMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId) {}

	FString NewMemberId;
	FString NewMemberDisplayName;
	FString NewMemberPlatform;
	FString NewMemberXmppResource;


	virtual const FString Type() const override
	{
		return TypeString;
	}

	virtual bool IsValid() const override
	{
		return FPartyMessageBase::IsValid() && !NewMemberId.IsEmpty() && !NewMemberDisplayName.IsEmpty();
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("newMemberId", NewMemberId);
		ONLINE_JSON_SERIALIZE("newMemberDisplayName", NewMemberDisplayName);
		ONLINE_JSON_SERIALIZE("newMemberPlatform", NewMemberPlatform);
		ONLINE_JSON_SERIALIZE("newMemberXmppResource", NewMemberXmppResource);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyMemberExitedMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyMemberExitedMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId)
	{
		Reason.PlaceholderValue = 0;
	}

	FString MemberId;

	union
	{
		EMemberExitedReason EnumValue;
		int32 PlaceholderValue;
	} Reason;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("memberId", MemberId);
		ONLINE_JSON_SERIALIZE("reason", Reason.PlaceholderValue);
	END_ONLINE_JSON_SERIALIZER
};

struct PartyLeaveRequestResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	PartyLeaveRequestResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId),
		  bSuccess(false) {}

	bool bSuccess;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("success", bSuccess);
	END_ONLINE_JSON_SERIALIZER
};

struct FPartyInvitationResponseMessageMcp : FPartyMessageBase
{
	static const FString TypeString;

	FPartyInvitationResponseMessageMcp(const FString& InPartyId)
		: FPartyMessageBase(InPartyId)
	{
		Response.PlaceholderValue = 0;
	}

	union
	{
		EInvitationResponse EnumValue;
		int32 PlaceholderValue;
	} Response;

	virtual const FString Type() const override
	{
		return TypeString;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		FPartyMessageBase::Serialize(Serializer, true);
		ONLINE_JSON_SERIALIZE("response", Response.PlaceholderValue);
	END_ONLINE_JSON_SERIALIZER
};

const FString FPartyInvitationMessageMcp::TypeString = TEXT("com.epicgames.party.invitation");
const FString FPartyUpdatePartyConfigurationMessageMcp::TypeString = TEXT("com.epicgames.party.updatepartyconfiguration");
const FString FPartyDataMessageMcp::TypeString = TEXT("com.epicgames.party.data");
const FString FPartyMemberDataMessageMcp::TypeString = TEXT("com.epicgames.party.memberdata");
const FString FPartyMemberPromotedMessageMcp::TypeString = TEXT("com.epicgames.party.memberpromoted");
const FString FPartyJoinRequestMessageMcp::TypeString = TEXT("com.epicgames.party.joinrequest");
const FString FPartyJoinRequestApprovedMessageMcp::TypeString = TEXT("com.epicgames.party.joinrequest.approved");
const FString FPartyJoinRequestRejectedMessageMcp::TypeString = TEXT("com.epicgames.party.joinrequest.rejected");
const FString FPartyJoinAcknowledgedMessageMcp::TypeString = TEXT("com.epicgames.party.joinacknowledged");
const FString FPartyJoinAcknowledgedResponseMessageMcp::TypeString = TEXT("com.epicgames.party.joinacknowledged.response");
const FString FPartyLeaveRequestMessageMcp::TypeString = TEXT("com.epicgames.party.leaverequest");
const FString FPartyLeaveRequestResponseMessageMcp::TypeString = TEXT("com.epicgames.party.leaverequest.response");
const FString FPartyMemberPromoteRequestMessageMcp::TypeString = TEXT("com.epicgames.party.memberpromoterequest");
const FString FPartyMemberPromoteRequestResponseMessageMcp::TypeString = TEXT("com.epicgames.party.memberpromoterequest.response");
const FString FPartyMemberKickRequestMessageMcp::TypeString = TEXT("com.epicgames.party.memberkickrequest");
const FString FPartyMemberKickRequestResponseMessageMcp::TypeString = TEXT("com.epicgames.party.memberkickrequest.response");
const FString FPartyMemberJoinedMessageMcp::TypeString = TEXT("com.epicgames.party.memberjoined");
const FString FPartyMemberExitedMessageMcp::TypeString = TEXT("com.epicgames.party.memberexited");
const FString PartyLeaveRequestResponseMessageMcp::TypeString = TEXT("com.epicgames.party.leaverequest.response");
const FString FPartyInvitationResponseMessageMcp::TypeString = TEXT("com.epicgames.party.invitationresponse");

template <typename TPendingOpType>
void FOnlinePartySystemMcp::DumpPendingOps(const TMap<FString, TPendingOpType>& PendingOpsMap) const
{
	for (auto It = PendingOpsMap.CreateConstIterator(); It; ++It)
	{
		const TPendingOpType& PendingOp = It.Value();
		UE_LOG_ONLINEPARTY(Display, TEXT("    UserId: %s PartyId: %s BoundDelegate: %d"), *PendingOp.LocalUserId->ToDebugString(), *PendingOp.PartyId->ToString(), PendingOp.CompletionDelegate.IsBound());
	}
}

template <typename TXmppMessage>
bool FOnlinePartySystemMcp::SendXmppMessageToParty(const FUniqueNetId& LocalUserId, const FOnlinePartyMcp& PartyInfo, const TXmppMessage& Message, bool bShouldExcludeSelf, const FUniqueNetId& SpecificUserToExclude)

{
	FXmppMessage XmppMsg;
	TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(LocalUserId);
	bool bSuccess = false;
	if (XmppConnection.IsValid() && XmppConnection->Messages().IsValid())
	{
		XmppMsg.Type = Message.Type();
		XmppMsg.Payload = Message.ToJson(false);

		int32 TargetCount = 0;
		int32 SentCount = 0;

		for (auto Pair : PartyInfo.Members)
		{
			TSharedRef<FOnlinePartyMemberMcp>& Member = Pair.Value;
			if (bShouldExcludeSelf && *Member->GetUserId() == LocalUserId)
			{
				continue;
			}
			if (SpecificUserToExclude.IsValid() && *Member->GetUserId() == SpecificUserToExclude)
			{
				continue;
			}
			TargetCount++;

			FString TargetResource;
			if (OSSConsoleVariables::CVarUsePartyMemberJidResource.GetValueOnGameThread() != 0)
			{
				TargetResource = Member->GetXmppResource();
			}

			XmppMsg.ToJid = FXmppUserJid(Member->GetUserId()->ToString(), FString(), TargetResource);

			if (XmppConnection->Messages()->SendMessage(Member->GetUserId()->ToString(), XmppMsg))
			{
				SentCount++;
			}
		}

		if (SentCount == TargetCount)
		{
			bSuccess = true;
		}
	}

	if (bSuccess)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::XmppMessage SendToParty success type=%s user=%s to=all  payload=%s"), *XmppMsg.Type, *LocalUserId.ToDebugString(), *XmppMsg.Payload);
	}
	else
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::XmppMessage SendToParty failure type=%s user=%s to=all payload=%s"), *XmppMsg.Type, *LocalUserId.ToDebugString(), *XmppMsg.Payload);
	}
	return bSuccess;
}

template <typename TXmppMessage>
bool FOnlinePartySystemMcp::SendXmppMessage(const FUniqueNetId& LocalUserId, const FUniqueNetId& RecipientId, const TXmppMessage& Message, const FString& XmppResource)
{
	FXmppMessage XmppMsg;
	TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(LocalUserId);
	bool bSuccess = false;
	if (XmppConnection.IsValid() && XmppConnection->Messages().IsValid())
	{
		XmppMsg.Type = Message.Type();
		XmppMsg.Payload = Message.ToJson(false);

		FString TargetResource;
		if (OSSConsoleVariables::CVarUsePartyMemberJidResource.GetValueOnGameThread() != 0)
		{
			TargetResource = XmppResource;
		}

		XmppMsg.ToJid = FXmppUserJid(RecipientId.ToString(), FString(), TargetResource);

		if (XmppConnection->Messages()->SendMessage(RecipientId.ToString(), XmppMsg))
		{
			UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::XmppMessage Send        success type=%s user=%s to=%s payload=%s"), *XmppMsg.Type, *LocalUserId.ToDebugString(), *RecipientId.ToDebugString(), *XmppMsg.Payload);
			bSuccess = true;
		}
		else
		{
			UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::XmppMessage Send        failure type=%s user=%s to=%s payload=%s"), *XmppMsg.Type, *LocalUserId.ToDebugString(), *RecipientId.ToDebugString(), *XmppMsg.Payload);
			bSuccess = false;
		}
	}
	return bSuccess;
}

class FOnlinePartyJoinInfoMcp : public IOnlinePartyJoinInfo
{
public:
	FOnlinePartyJoinInfoMcp() {}

	FOnlinePartyJoinInfoMcp(const FUniqueNetId& InSourceId, const FString& AppId, const FString& BuildId, const FOnlinePartyMcp& InParty)
	{
		JoinData = FOnlinePartyJoinInfoData(InSourceId, AppId, BuildId, InParty);
		ClientData = FOnlinePartyData();
	}

	FOnlinePartyJoinInfoMcp(const FUniqueNetId& InSourceId, const FString& InXmppResource, const FPartyInvitationMessageMcp& Message)
	{
		JoinData = FOnlinePartyJoinInfoData(
			InSourceId,
			Message.DisplayName,
			FOnlinePartyIdMcp(Message.PartyId),
			FOnlinePartyTypeId(Message.PartyTypeId),
			FUniqueNetIdString(Message.LeaderUserId),
			Message.LeaderDisplayName,
			Message.AccessKey,
			Message.AppId,
			Message.BuildId,
			false,
			true,
			false,
			0
		);
		ClientData = FOnlinePartyData();
		ClientData.FromJson(Message.ClientData);
	}

	// IOnlinePartyJoinInfo
	virtual bool IsValid() const override
	{
		return JoinData.PartyId->IsValid() && JoinData.PartyTypeId != 0 && JoinData.LeaderId->IsValid() && !JoinData.BuildId.IsEmpty() && !JoinData.AppId.IsEmpty();
	}

	virtual const TSharedRef<const FOnlinePartyId>& GetPartyId() const override { return *reinterpret_cast<const TSharedRef<const FOnlinePartyId>*>(&JoinData.PartyId); }
	virtual const FOnlinePartyTypeId GetPartyTypeId() const override { return FOnlinePartyTypeId(JoinData.PartyTypeId); }
	virtual const TSharedRef<const FUniqueNetId>& GetLeaderId() const override { return *reinterpret_cast<const TSharedRef<const FUniqueNetId>*>(&JoinData.LeaderId); }
	virtual const FString& GetLeaderDisplayName() const override { return JoinData.LeaderDisplayName; }
	virtual const TSharedRef<const FUniqueNetId>& GetSourceUserId() const override { return *reinterpret_cast<const TSharedRef<const FUniqueNetId>*>(&JoinData.SourceId); }
	virtual const FString& GetSourceDisplayName() const override { return JoinData.SourceDisplayName; }
	virtual bool HasKey() const override { return !JoinData.Key.IsEmpty(); }
	virtual bool HasPassword() const override { return JoinData.PartyFlags.HasPassword != 0; }
	virtual bool IsAcceptingMembers() const override { return JoinData.PartyFlags.IsAcceptingMembers != 0; }
	virtual bool IsPartyOfOne() const override { return JoinData.PartyFlags.IsPartyOfOne != 0; }
	virtual int32 GetNotAcceptingReason() const override { return JoinData.NotAcceptingReason; }
	virtual const FString& GetAppId() const override { return JoinData.AppId; }
	virtual const FString& GetBuildId() const override { return JoinData.BuildId; }
	virtual const FOnlinePartyData& GetClientData() const override { return ClientData; }

	virtual bool CanJoin() const override
	{
		return IsAcceptingMembers() && JoinData.LeaderId->IsValid() && !JoinData.Key.IsEmpty();
	}

	virtual bool CanJoinWithPassword() const override
	{
		return IsAcceptingMembers() && JoinData.LeaderId->IsValid() && HasPassword();
	}

	virtual bool CanRequestAnInvite() const override
	{
		return IsAcceptingMembers() && JoinData.LeaderId->IsValid();
	}

	void FromJson(const FString& Json)
	{
		JoinData.FromJson(Json);
	}

	FString ToJson() const
	{
		return JoinData.ToJson();
	}

	void FromToken(const FString& Token)
	{
		TArray<FString> TokenComponents;
		if (Token.ParseIntoArray(TokenComponents, TEXT(":"), true) == 6)
		{
			JoinData.AppId = TokenComponents[0];
			JoinData.BuildId = TokenComponents[1];
			JoinData.LeaderId = MakeShared<FUniqueNetIdString>(TokenComponents[2]);
			JoinData.PartyId = MakeShared<FOnlinePartyIdMcp>(TokenComponents[3]);
			JoinData.PartyTypeId = FCString::Atoi(*TokenComponents[4]);
			JoinData.Key = TokenComponents[5];
		}
	}

	FString ToToken() const
	{
		return FString::Printf(TEXT("-party_joininfo_token=%s:%s:%s:%s:%d:%s"),
		                       *JoinData.AppId,
		                       *JoinData.BuildId,
		                       *JoinData.LeaderId->ToString(),
		                       *JoinData.PartyId->ToString(),
		                       JoinData.PartyTypeId,
		                       *JoinData.Key);
	}

	FString GetAccessKey() const
	{
		return JoinData.Key;
	}

private:
	FOnlinePartyJoinInfoData JoinData;
	FOnlinePartyData ClientData;
};

FOnlinePartyMemberMcp::FOnlinePartyMemberMcp(const FString& InUserId, const FString& InDisplayName, const FString& InSanitizedDisplayName, const FString& InPlatform, const FString& InXmppResource, EMemberState InMemberState)
	: UserId(MakeShared<FUniqueNetIdString>(InUserId)),
	  DisplayName(InDisplayName),
	  SanitizedDisplayName(InSanitizedDisplayName),
	  bIsSanitizingDisplayName(false),
	  Platform(InPlatform),
	  XmppResource(InXmppResource),
	  MemberState(InMemberState),
	  MemberPreviousState(EMemberState::Unknown),
	  bHasReceivedPartyMemberData(false),
	  MemberData(MakeShared<FOnlinePartyData>()),
	  MemberDataChangedSyncCount(0),
	  LocalMemberDataChangeSyncCount(0),
	  RemoteMemberDataChangeSyncCount(0),
	  CreationTime(FPlatformTime::Seconds()),
	  ElapsedTimeSinceLastStateChange(0.0f) {}

TSharedRef<const FUniqueNetId> FOnlinePartyMemberMcp::GetUserId() const
{
	return UserId;
}

FString FOnlinePartyMemberMcp::GetRealName() const
{
	return FString();
}

FString FOnlinePartyMemberMcp::GetDisplayName(const FString& InPlatform) const
{
	return SanitizedDisplayName.IsEmpty() ? DisplayName : SanitizedDisplayName;
}

bool FOnlinePartyMemberMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return false;
}

TSharedPtr<FOnlinePartyMemberMcp> FOnlinePartyMcp::GetLeader(bool bIncludeSanitizing) const
{
	if (LeaderId.IsValid() && LeaderId->IsValid())
	{
		return GetMember(*LeaderId, bIncludeSanitizing);
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMemberMcp> FOnlinePartyMcp::GetMember(const FString& UserIdString, bool bIncludeSanitizing) const
{
	const TSharedRef<FOnlinePartyMemberMcp>* Member = Members.Find(UserIdString);
	if (Member && (bIncludeSanitizing || !(*Member)->GetSanitizingDisplayName()))
	{
		return *Member;
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMemberMcp> FOnlinePartyMcp::GetMember(const FUniqueNetId& UserId, bool bIncludeSanitizing) const
{
	const TSharedRef<FOnlinePartyMemberMcp>* Member = Members.Find(UserId.ToString());
	if (Member && (bIncludeSanitizing || !(*Member)->GetSanitizingDisplayName()))
	{
		return *Member;
	}
	return nullptr;
}

int FOnlinePartyMcp::ActiveMemberCount(bool bIncludeSanitizing) const
{
	int Count = 0;
	for (const TPair<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyMemberMcp>>& MemberPair : Members)
	{
		const TSharedRef<FOnlinePartyMemberMcp>& Member = MemberPair.Value;
		if (Member->MemberState == EMemberState::Active && (bIncludeSanitizing || !Member->GetSanitizingDisplayName()))
		{
			++Count;
		}
	}

	return Count;
}

int FOnlinePartyMcp::GetMemberCount(bool bIncludeSanitizing) const
{
	if (bIncludeSanitizing) return Members.Num();

	int Count = 0;
	for (const auto& Member : Members)
	{
		if (!Member.Value->GetSanitizingDisplayName())
		{
			++Count;
		}
	}
	return Count;
}

bool FOnlinePartyMcp::CanLocalUserInvite(const FUniqueNetId& LocalUserId) const
{
	bool bHasPermissions = false;
	if (Config->InvitePermissions == PartySystemPermissions::EInvitePermissions::Anyone)
	{
		bHasPermissions = true;
	}
	else if (Config->InvitePermissions == PartySystemPermissions::EInvitePermissions::Friends)
	{
		bHasPermissions = McpSubsystem->GetMcpFriendsService()->IsFriend(LocalUserId, *LeaderId);
	}
	else if (Config->InvitePermissions == PartySystemPermissions::EInvitePermissions::Leader)
	{
		bHasPermissions = IsLeader(LocalUserId);
	}
	else if (Config->InvitePermissions == PartySystemPermissions::EInvitePermissions::Noone)
	{
		bHasPermissions = false;
	}

	return bHasPermissions && Members.Num() < Config->MaxMembers;
}

uint64 ConvertFStringToUInt64(const FString& InString, uint64 InitialValue)
{
	for (int32 Index = 0; Index < InString.Len(); ++Index)
	{
		const uint64 ConvertedValue = InString[Index];
		ensure(ConvertedValue > 0);
		InitialValue = ConvertedValue * ((InitialValue << 8) + 1);
	}
	return InitialValue;
}

TSharedRef<const FUniqueNetId> FOnlinePartyMcp::DetermineNextLeader() const
{
	UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::DetermineNextLeader - Starting Calculation"));

	// Use a hash of the party ID as the seed for the leader election
	const uint64 PartyHash = ConvertFStringToUInt64(PartyId->ToString(), 0);

	uint64 WinningHash = 0;
	TSharedPtr<const FOnlinePartyMemberMcp> WinningMember = nullptr;
	TSharedPtr<const FUniqueNetId> NextLeaderId = nullptr;

	for (const TPair<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyMemberMcp>>& MemberPair : Members)
	{
		const TSharedRef<FOnlinePartyMemberMcp>& Member = MemberPair.Value;
		if (Member->MemberState == EMemberState::Active)
		{
			const uint64 UserIdHash = ConvertFStringToUInt64(Member->UserId->ToString(), PartyHash);
			UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::DetermineNextLeader - User %s generates %llu"), *Member->GetUserId()->ToDebugString(), UserIdHash);

			// Simply choose the user with the highest hash
			if (UserIdHash > WinningHash)
			{
				WinningHash = UserIdHash;
				WinningMember = Member;
				NextLeaderId = Member->GetUserId();
			}
		}
	}

	FString WinningMemberIdString = TEXT("Invalid");
	if (WinningMember.IsValid())
	{
		WinningMemberIdString = WinningMember->GetUserId()->ToDebugString();
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::DetermineNextLeader - Winner %s"), *WinningMemberIdString);

	if (NextLeaderId.IsValid())
	{
		return NextLeaderId.ToSharedRef();
	}
	else
	{
		return MakeShareable(new FUniqueNetIdString(TEXT("Invalid")));
	}
}

FString FOnlinePartyMcp::DumpState() const
{
	return FString::Printf(
		TEXT("Party Info: Id=%s State=%s LeaderId=%s AccessKey=%s RoomId=%s RoomPassword=%s Muc=%d MucState=%s"),
		*PartyId->ToDebugString(),
		ToString(State),
		LeaderId.IsValid() ? *LeaderId->ToDebugString() : TEXT("Invalid"),
		*AccessKey,
		*RoomId,
		*RoomPassword,
		bHasMucRoom,
		ToString(MucRoomConnectionState)
	);
}

bool FOnlinePartyMcp::HasPendingInvite(const FUniqueNetId& UserId) const
{
	for (auto It = SentInviteUserIdArray.CreateConstIterator(); It; ++It)
	{
		if (**It == UserId)
		{
			return true;
		}
	}
	return false;
}

bool FOnlinePartyMcp::IsJoinable() const
{
	return Config->bIsAcceptingMembers && Members.Num() < Config->MaxMembers;
}

bool FOnlinePartyMcp::IsMember(const FString& UserIdString, bool bIncludeSanitizing) const
{
	return GetMember(UserIdString, bIncludeSanitizing).IsValid();
}

bool FOnlinePartyMcp::IsMember(const FUniqueNetId& UserId, bool bIncludeSanitizing) const
{
	return GetMember(UserId, bIncludeSanitizing).IsValid();
}

bool FOnlinePartyMcp::IsLeader(const FUniqueNetId& UserId) const
{
	return LeaderId.IsValid() && LeaderId->IsValid() && *LeaderId == UserId;
}

bool FOnlinePartyMcp::RemovePendingInvite(const FUniqueNetId& UserId)
{
	if (SentInviteUserIdArray.Num() == 0)
	{
		return false;
	}

	for (int Index = 0; Index < SentInviteUserIdArray.Num(); ++Index)
	{
		if (*SentInviteUserIdArray[Index] == UserId)
		{
			SentInviteUserIdArray.RemoveAtSwap(Index);
			return true;
		}
	}
	return false;
}

FOnlinePartySystemMcp::FOnlinePartySystemMcp(FOnlineSubsystemMcp* InSubsystem)
	:
	FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlinePartyMcp")),
	PendingCreateResponseTimeout(10.0f),
	PendingJoinResponseTimeout(10.0f),
	PendingLeaveResponseTimeout(10.0f),
	PendingKickResponseTimeout(10.0f),
	PendingJoinRequestTimeout(10.0f),
	DisconnectingToDisconnectedTimeout(10.0f),
	bSuppressJoinDelegates(false),
	bHasCommandLineInviteBeenExternallyConsumed(false),
	bHasCommandLineInviteBeenInternallyConsumed(false)
{
	if (!GConfig->GetFloat(TEXT("OnlineSubsystem"), TEXT("PartyPendingCreateResponseTimeout"), PendingCreateResponseTimeout, GEngineIni))
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("Missing PartyPendingCreateResponseTimeout key in OnlineSubsystem of DefaultEngine.ini"));
	}

	if (!GConfig->GetFloat(TEXT("OnlineSubsystem"), TEXT("PartyPendingJoinResponseTimeout"), PendingJoinResponseTimeout, GEngineIni))
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("Missing PartyPendingJoinResponseTimeout key in OnlineSubsystem of DefaultEngine.ini"));
	}

	if (!GConfig->GetFloat(TEXT("OnlineSubsystem"), TEXT("PartyPendingLeaveResponseTimeout"), PendingLeaveResponseTimeout, GEngineIni))
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("Missing PartyPendingLeaveResponseTimeout key in OnlineSubsystem of DefaultEngine.ini"));
	}

	if (!GConfig->GetFloat(TEXT("OnlineSubsystem"), TEXT("PartyPendingKickResponseTimeout"), PendingKickResponseTimeout, GEngineIni))
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("Missing PartyPendingKickResponseTimeout key in OnlineSubsystem of DefaultEngine.ini"));
	}

	if (!GConfig->GetFloat(TEXT("OnlineSubsystem"), TEXT("PartyPendingJoinRequestTimeout"), PendingJoinRequestTimeout, GEngineIni))
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("Missing PartyPendingJoinRequestTimeout key in OnlineSubsystem of DefaultEngine.ini"));
	}

	CheckPendingCmdLineInvite();
}

void FOnlinePartySystemMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::HandleXmppConnectionCreated"));
	if (Connection->Messages().IsValid())
	{
		OnXmppMessageReceivedDelegateHandle = Connection->Messages()->OnReceiveMessage().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppMessageReceived);
	}

	if (Connection->MultiUserChat().IsValid())
	{
		OnXmppCreateRoomDelegateHandle = Connection->MultiUserChat()->OnRoomCreated().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppJoinRoom);
		OnXmppJoinPublicRoomDelegateHandle = Connection->MultiUserChat()->OnJoinPublicRoom().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppJoinRoom);
		OnXmppJoinPrivateRoomDelegateHandle = Connection->MultiUserChat()->OnJoinPrivateRoom().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppJoinRoom);
		OnXmppRoomMemberExitDelegateHandle = Connection->MultiUserChat()->OnRoomMemberExit().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppRoomMemberExit);
	}

	OnXmppLoginChangedDelegateHandle = Connection->OnLoginChanged().AddThreadSafeSP(this, &FOnlinePartySystemMcp::OnXmppLoginChanged);
}

void FOnlinePartySystemMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::HandleXmppConnectionRemoved"));
	if (Connection->Messages().IsValid())
	{
		Connection->Messages()->OnReceiveMessage().Remove(OnXmppMessageReceivedDelegateHandle);
	}
	if (Connection->MultiUserChat().IsValid())
	{
		Connection->MultiUserChat()->OnRoomCreated().Remove(OnXmppCreateRoomDelegateHandle);
		Connection->MultiUserChat()->OnJoinPublicRoom().Remove(OnXmppJoinPublicRoomDelegateHandle);
		Connection->MultiUserChat()->OnJoinPrivateRoom().Remove(OnXmppJoinPrivateRoomDelegateHandle);
		Connection->MultiUserChat()->OnRoomMemberExit().Remove(OnXmppRoomMemberExitDelegateHandle);
	}
	Connection->OnLoginChanged().Remove(OnXmppLoginChangedDelegateHandle);

	for (const TPair<FString, FPendingPartyOp<FOnLeavePartyComplete>>& PendingLeaveOp : PendingLeaveOps)
	{
		PendingLeaveOp.Value.CompletionDelegate.ExecuteIfBound(*PendingLeaveOp.Value.LocalUserId, *PendingLeaveOp.Value.PartyId, ELeavePartyCompletionResult::NoResponse);
	}
	PendingCreateOps.Reset();
	PendingJoinOps.Reset();
	PendingLeaveOps.Reset();
	PendingKickOps.Reset();
	PendingPromoteOps.Reset();
}

void FOnlinePartySystemMcp::HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus)
{
	if (LoginStatus == ELoginStatus::LoggedIn)
	{
		if (CommandLineInvite.IsValid() && !bHasCommandLineInviteBeenInternallyConsumed)
		{
			bHasCommandLineInviteBeenInternallyConsumed = true;
			PendingInvites.FindOrAdd(UserId.ToString()).Add(CommandLineInvite.ToSharedRef());
		}
		LocalUserDataMap.Add(UserId.ToString(), MakeShared<FUserData>());
	}
	else if (LoginStatus == ELoginStatus::NotLoggedIn)
	{
		LocalUserDataMap.Remove(UserId.ToString());
	}
}

bool FOnlinePartySystemMcp::CreateParty(const FUniqueNetId& LocalUserId, const FOnlinePartyTypeId PartyTypeId, const FPartyConfiguration& PartyConfig, const FOnCreatePartyComplete& Delegate)
{
	const FString PartyIdStr = FGuid::NewGuid().ToString();
	const FString AccessKeyStr = FGuid::NewGuid().ToString();

	const TSharedRef<FOnlinePartyMcp> PartyInfo = MakeShared<FOnlinePartyMcp>(McpSubsystem, PartyIdStr, PartyTypeId);
	PartyInfo->Config = MakeShared<FPartyConfiguration>(PartyConfig);
	PartyInfo->AccessKey = AccessKeyStr;
	PartyInfo->RoomPassword = AccessKeyStr;

	return InternalCreateParty(LocalUserId, PartyIdStr, PartyInfo, Delegate);
}

bool FOnlinePartySystemMcp::UpdateParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FPartyConfiguration& NewPartyConfig, bool bShouldRegenerateReservationKey, const FOnUpdatePartyComplete& Delegate)
{
	FString ErrorStr;

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestLeadership(LocalUserId, PartyId);
	if (PartyInfo.IsValid() && NewPartyConfig.MaxMembers >= PartyInfo->GetMemberCount(true))
	{
		*PartyInfo->Config = NewPartyConfig;

		if (bShouldRegenerateReservationKey)
		{
			const FString NewAccessKeyStr = FGuid::NewGuid().ToString();
			PartyInfo->AccessKey = NewAccessKeyStr;
		}

		if (InternalUpdateParty(LocalUserId, *PartyInfo, ErrorStr))
		{
			Delegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, EUpdateConfigCompletionResult::Succeeded);
			UE_LOG_ONLINEPARTY(Verbose, TEXT("UpdateParty request success. user(%s)"), *LocalUserId.ToDebugString());
			return true;
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("Desired party size is less that current number of members %s"), *PartyId.ToDebugString());
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("UpdateParty request failure. user(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);
		Delegate.ExecuteIfBound(LocalUserId, PartyId, EUpdateConfigCompletionResult::UnknownInternalFailure);
	}
	return false;
}

bool FOnlinePartySystemMcp::JoinParty(const FUniqueNetId& LocalUserId, const IOnlinePartyJoinInfo& OnlinePartyJoinInfo, const FOnJoinPartyComplete& Delegate)
{
	EJoinPartyCompletionResult Result;

	if (OnlinePartyJoinInfo.IsValid())
	{
		if (OnlinePartyJoinInfo.GetAppId() == McpSubsystem->GetAppId())
		{
			if (OnlinePartyJoinInfo.GetBuildId() == FString::Printf(TEXT("%d"), GetBuildUniqueId()))
			{
				const FOnlinePartyJoinInfoMcp OnlinePartyJoinInfoMcp = static_cast<const FOnlinePartyJoinInfoMcp&>(OnlinePartyJoinInfo);
				return InternalJoinParty(LocalUserId,
				                         *OnlinePartyJoinInfoMcp.GetPartyId(),
				                         OnlinePartyJoinInfoMcp.GetPartyTypeId(),
				                         *OnlinePartyJoinInfoMcp.GetLeaderId(),
				                         OnlinePartyJoinInfoMcp.GetAccessKey(),
				                         Delegate);
			}
		}
		Result = EJoinPartyCompletionResult::BadBuild;
	}
	else
	{
		Result = EJoinPartyCompletionResult::JoinInfoInvalid;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::JoinParty request failed. user=%s error=JoinInfo invalid for join"), *LocalUserId.ToDebugString());
	Delegate.ExecuteIfBound(LocalUserId, FOnlinePartyIdMcp(), Result, 0);
	return false;
}

FString GetLocalUserXmppResource(const FOnlineSubsystemMcp* McpSubsystem, const FUniqueNetId& LocalUserId)
{
	TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(LocalUserId);
	if (XmppConnection.IsValid())
	{
		return XmppConnection->GetUserJid().Resource;
	}
	return FString();
}


bool FOnlinePartySystemMcp::LeaveParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnLeavePartyComplete& Delegate)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::LeaveParty - started - userId=%s partyId=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());

	FString ErrorStr;
	ELeavePartyCompletionResult Result = ELeavePartyCompletionResult::UnknownInternalFailure;

	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> Member;
	if (GetPartyInfoAndMember(LocalUserId, PartyId, PartyInfo, Member, false))
	{
		const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(LocalUserId);
		if (XmppConnection.IsValid() && XmppConnection->GetLoginStatus() == EXmppLoginStatus::LoggedIn)
		{
			const FPartyLeaveRequestMessageMcp LeaveRequestMessage(PartyId.ToString());

			if (SendXmppMessage(LocalUserId, LocalUserId, LeaveRequestMessage, GetLocalUserXmppResource(McpSubsystem, LocalUserId)))
			{
				const FPendingPartyOp<FOnLeavePartyComplete> PendingOp(MakeShared<FUniqueNetIdString>(LocalUserId), PartyInfo->PartyId, Delegate);
				PendingLeaveOps.Add(PartyId.ToString(), PendingOp);
				PartyInfo->State = EPartyState::LeavePending;
				// Result = ELeavePartyCompletionResult::Succeeded;
				UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::LeaveParty success. userId=%s partyId=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());
				return true;
			}
			else
			{
				UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::LeaveParty failed to send LeaveRequest message to xmpp. userId=%s partyId=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());
			}
		}

		PartyInfo->State = EPartyState::CleanUp;
		Result = ELeavePartyCompletionResult::Succeeded;
	}
	else if (PendingLeaveOps.Contains(PartyId.ToString()))
	{
		ErrorStr = TEXT("Leave pending for party");
		Result = ELeavePartyCompletionResult::LeavePending;
	}
	else
	{
		ErrorStr = TEXT("Unknown party(or not member of party)");
		Result = ELeavePartyCompletionResult::UnknownParty;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::LeaveParty failure. userId=%s partyId=%s error=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString(), *ErrorStr);
	return Result == ELeavePartyCompletionResult::Succeeded;
}

bool FOnlinePartySystemMcp::ApproveJoinRequest(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& RequesterId, bool bIsApproved, int32 DeniedResultCode)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::ApproveJoinRequest - entered - user(%s) party(%s) requester(%s)"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString(), *RequesterId.ToDebugString());

	FString ErrorStr;
	TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(PartyId.ToString());
	if (PartyInfo)
	{
		TSharedRef<FOnlinePartyPendingJoinRequestInfoMcp>* JoinInfo = (*PartyInfo)->PendingJoinRequests.Find(RequesterId.ToString());
		if (JoinInfo)
		{
			if (bIsApproved && (*PartyInfo)->GetMemberCount(true) < (*PartyInfo)->Config->MaxMembers)
			{
				FPartyJoinRequestApprovedMessageMcp JoinRequestApprovedMessage(PartyInfo->Get());

				for (auto MembersIt = (*PartyInfo)->Members.CreateConstIterator(); MembersIt; ++MembersIt)
				{
					const TSharedRef<FOnlinePartyMemberMcp>& Member = MembersIt.Value();
					JoinRequestApprovedMessage.MemberUserIdArray.Add(Member->GetUserId()->ToString());
					JoinRequestApprovedMessage.MemberDisplayNameArray.Add(Member->GetDisplayName());
					JoinRequestApprovedMessage.MemberPlatformArray.Add(Member->GetPlatform());
					JoinRequestApprovedMessage.MemberXmppResourceArray.Add(Member->GetXmppResource());
				}

				if (SendXmppMessage(LocalUserId, RequesterId, JoinRequestApprovedMessage, (*JoinInfo)->SenderResource))
				{
					InternalRemoveInvitesBySender(LocalUserId, RequesterId);

					const TSharedPtr<FOnlinePartyMemberMcp> NewMember = MakeShared<FOnlinePartyMemberMcp>(
						RequesterId.ToString(),
						(*JoinInfo)->SenderDisplayName,
						(*JoinInfo)->SanitizedSenderDisplayName,
						(*JoinInfo)->SenderPlatform,
						(*JoinInfo)->SenderResource,
						EMemberState::Pending);

					(*PartyInfo)->Members.Add(RequesterId.ToString(), NewMember.ToSharedRef());
					(*PartyInfo)->PendingJoinRequests.Remove(RequesterId.ToString());

					UE_LOG_ONLINEPARTY(Verbose, TEXT("ApproveJoinRequest request success. user=%s"), *LocalUserId.ToDebugString());
					return true;
				}
			}
			else
			{
				FPartyJoinRequestRejectedMessageMcp JoinRequestRejectedMessage(PartyId.ToString());
				if ((*PartyInfo)->GetMemberCount(true) < (*PartyInfo)->Config->MaxMembers)
				{
					JoinRequestRejectedMessage.RejectionType.EnumValue = EJoinRequestRejectionType::Rejected;
					JoinRequestRejectedMessage.RejectionParam = FString::Printf(TEXT("%d"), DeniedResultCode);
				}
				else
				{
					JoinRequestRejectedMessage.RejectionType.EnumValue = EJoinRequestRejectionType::NoSpace;
				}

				if (SendXmppMessage(LocalUserId, RequesterId, JoinRequestRejectedMessage, (*JoinInfo)->SenderResource))
				{
					(*PartyInfo)->PendingJoinRequests.Remove(RequesterId.ToString());

					UE_LOG_ONLINEPARTY(Verbose, TEXT("ApproveJoinRequest request success. user=%s"), *LocalUserId.ToDebugString());
					return true;
				}
			}

			ErrorStr = FString::Printf(TEXT("Failed to send message for to user %s for PartyId %s"), *RequesterId.ToDebugString(), *PartyId.ToDebugString());
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("No pending join request for user %s in PartyId %s"), *RequesterId.ToDebugString(), *PartyId.ToDebugString());
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("Failed to find PartyId %s"), *PartyId.ToDebugString());
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("ApproveJoinRequest request failed. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	return false;
}

bool FOnlinePartySystemMcp::SendInvitation(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FPartyInvitationRecipient& Recipient, const FOnlinePartyData& ClientData, const FOnSendPartyInvitationComplete& Delegate)
{
	FString ErrorStr;
	ESendPartyInvitationCompletionResult Result = ESendPartyInvitationCompletionResult::UnknownInternalFailure;

	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> Member;
	if (LocalUserId == *Recipient.Id)
	{
		ErrorStr = FString::Printf(TEXT("Can't invite self to party %s"), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::AlreadyInParty;
	}
	else if (!GetPartyInfoAndMember(LocalUserId, PartyId, PartyInfo, Member, false))
	{
		ErrorStr = FString::Printf(TEXT("Not a member of party id %s"), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::AlreadyInParty;
	}
	else if (PartyInfo->Members.Contains(Recipient.Id->ToString()))
	{
		ErrorStr = FString::Printf(TEXT("user %s is already a member in party %s"), *Recipient.Id->ToDebugString(), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::AlreadyInParty;
	}
	else if (PartyInfo->HasPendingInvite(*Recipient.Id))
	{
		ErrorStr = FString::Printf(TEXT("user %s is already a pending invite in party %s"), *Recipient.Id->ToDebugString(), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::InvitePending;
	}
	else if (!PartyInfo->CanLocalUserInvite(LocalUserId))
	{
		ErrorStr = FString::Printf(TEXT("No permission to invite to party %s"), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::NoPermission;
	}
	else if (PartyInfo->GetMemberCount(true) >= PartyInfo->Config->MaxMembers)
	{
		ErrorStr = FString::Printf(TEXT("no space in party %s"), *PartyId.ToDebugString());
		Result = ESendPartyInvitationCompletionResult::PartyFull;
	}
	else
	{
		FPartyInvitationMessageMcp InvitationMessage(PartyId.ToString());
		InvitationMessage.PartyTypeId = PartyInfo->PartyTypeId.GetValue();
		InvitationMessage.DisplayName = Member->GetDisplayName();
		InvitationMessage.Platform = Member->GetPlatform();

		TSharedPtr<FOnlinePartyMemberMcp> Leader = PartyInfo->GetLeader(true);
		InvitationMessage.LeaderUserId = Leader->GetUserId()->ToString();
		InvitationMessage.LeaderDisplayName = Leader->GetDisplayName();

		InvitationMessage.AccessKey = PartyInfo->AccessKey;
		InvitationMessage.AppId = McpSubsystem->GetAppId();
		InvitationMessage.BuildId = FString::Printf(TEXT("%d"), GetBuildUniqueId());

		ClientData.ToJsonFull(InvitationMessage.ClientData);
		ClientData.OnPacketSent(InvitationMessage.ClientData.Len(), 1, false);
		if (SendXmppMessage(LocalUserId, *Recipient.Id, InvitationMessage, Recipient.PlatformData))
		{
			Result = ESendPartyInvitationCompletionResult::Succeeded;
			PartyInfo->SentInviteUserIdArray.Add(MakeShared<FUniqueNetIdString>(*Recipient.Id));
			TriggerOnPartyInvitesChangedDelegates(LocalUserId);
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("failed sending party invite %s"), *PartyId.ToDebugString());
			Result = ESendPartyInvitationCompletionResult::UnknownInternalFailure;
		}
	}

	if (Result != ESendPartyInvitationCompletionResult::Succeeded)
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("SendInvite party request failure. user(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);
	}
	else
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("SendInvite party request success. user(%s)"), *LocalUserId.ToDebugString());
	}

	Delegate.ExecuteIfBound(LocalUserId, PartyId, *Recipient.Id, Result);
	return Result == ESendPartyInvitationCompletionResult::Succeeded;
}

bool FOnlinePartySystemMcp::AcceptInvitation(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId)
{
	FString ErrorStr;
	FInviteArray& UserInvites = PendingInvites.FindOrAdd(LocalUserId.ToString());
	TSharedPtr<FOnlinePartyJoinInfoMcp> FoundInvite = UserInvites.FindBySourceId(SenderId);

	if (!FoundInvite.IsValid())
	{
		ErrorStr = FString::Printf(TEXT("Couldn't find valid invite item for invite from %s"), *SenderId.ToDebugString());
	}
	else
	{
		FPartyInvitationResponseMessageMcp InviteResponseMessage(FoundInvite->GetPartyId()->ToString());
		InviteResponseMessage.Response.EnumValue = EInvitationResponse::Accepted;

		if (SendXmppMessage(LocalUserId, *FoundInvite->GetLeaderId(), InviteResponseMessage, FString()))
		{
			if (UserInvites.Remove(FoundInvite.ToSharedRef()) > 0)
			{
				TriggerOnPartyInvitesChangedDelegates(LocalUserId);
			}
			UE_LOG_ONLINEPARTY(Warning, TEXT("AcceptInvitation request success. user(%s)"), *LocalUserId.ToDebugString());
			return true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Couldn't send invite response to %s for party %s"), *SenderId.ToDebugString(), *FoundInvite->GetPartyId()->ToDebugString());
		}
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("AcceptInvitation request failed. user(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);

	return false;
}

bool FOnlinePartySystemMcp::RejectInvitation(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId)
{
	FString ErrorStr;
	FInviteArray& UserInvites = PendingInvites.FindOrAdd(LocalUserId.ToString());
	TSharedPtr<FOnlinePartyJoinInfoMcp> FoundInvite = UserInvites.FindBySourceId(SenderId);

	if (FoundInvite.IsValid())
	{
		FPartyInvitationResponseMessageMcp InviteResponseMessage(FoundInvite->GetPartyId()->ToString());
		InviteResponseMessage.Response.EnumValue = EInvitationResponse::Rejected;

		if (SendXmppMessage(LocalUserId, *FoundInvite->GetSourceUserId(), InviteResponseMessage, FString()))
		{
			if (UserInvites.Remove(FoundInvite.ToSharedRef()) > 0)
			{
				TriggerOnPartyInvitesChangedDelegates(LocalUserId);
			}
			UE_LOG_ONLINEPARTY(Warning, TEXT("RejectInvitation request success. user(%s)"), *LocalUserId.ToDebugString());
			return true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Couldn't send invite response to %s for party %s"), *SenderId.ToDebugString(), *FoundInvite->GetPartyId()->ToDebugString());
		}
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("RejectInvitation request failed. user(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);

	return false;
}

void FOnlinePartySystemMcp::ClearInvitations(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderId, const FOnlinePartyId* PartyId)
{
	FInviteArray* UserInvites = PendingInvites.Find(LocalUserId.ToString());
	if (UserInvites && PartyId)
	{
		const TSharedPtr<FOnlinePartyJoinInfoMcp> FoundInvite = UserInvites->FindBySourceIdAndPartyId(SenderId, PartyId->ToString());
		if (FoundInvite.IsValid())
		{
			if (UserInvites->Remove(FoundInvite.ToSharedRef()) > 0)
			{
				TriggerOnPartyInvitesChangedDelegates(LocalUserId);
			}
		}
	}
}

bool FOnlinePartySystemMcp::KickMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& TargetMemberId, const FOnKickPartyMemberComplete& Delegate)
{
	FString ErrorStr;
	EKickMemberCompletionResult Result = EKickMemberCompletionResult::UnknownInternalFailure;
	TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestLeadership(LocalUserId, PartyId);
	if (PartyInfo.IsValid())
	{
		TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PartyInfo->GetMember(TargetMemberId, true);
		if (TargetMember.IsValid())
		{
			if (TargetMember->MemberState == EMemberState::Active)
			{
				TMap<FString, FPendingPartyOp<FOnKickPartyMemberComplete>>& PartyPendingKicks = PendingKickOps.FindOrAdd(PartyId.ToString());
				if (!PartyPendingKicks.Find(TargetMemberId.ToString()))
				{
					FPartyMemberKickRequestMessageMcp KickRequestMessage(PartyId.ToString());
					KickRequestMessage.ActionTargetUserId = TargetMemberId.ToString();

					if (SendXmppMessage(LocalUserId, LocalUserId, KickRequestMessage, GetLocalUserXmppResource(McpSubsystem, LocalUserId)))
					{
						TargetMember->MemberPreviousState = TargetMember->MemberState;
						TargetMember->MemberState = EMemberState::Kicking;
						TargetMember->ElapsedTimeSinceLastStateChange = 0.0;

						const FPendingPartyOp<FOnKickPartyMemberComplete> PendingOp(LocalUserId.AsShared(), PartyId.AsShared(), Delegate);
						PartyPendingKicks.Add(TargetMemberId.ToString(), PendingOp);

						UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::KickMember - Success. user(%s)"), *LocalUserId.ToDebugString());
						return true;
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("Failed to send kick message for user %s in party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
						Result = EKickMemberCompletionResult::MessagingFailure;
					}
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Unknown member %s in party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Unknown member %s in party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Unknown member %s in party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
			Result = EKickMemberCompletionResult::RemoteMemberNotMember;
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("Unknown party %s"), *PartyId.ToDebugString());
		Result = EKickMemberCompletionResult::UnknownParty;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::KickMember - Failed. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserId, PartyId, TargetMemberId, Result);
	return false;
}

bool FOnlinePartySystemMcp::PromoteMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& TargetMemberId, const FOnPromotePartyMemberComplete& Delegate)
{
	FString ErrorStr;
	EPromoteMemberCompletionResult Result = EPromoteMemberCompletionResult::UnknownInternalFailure;
	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> LocalMember;
	GetPartyInfoAndMember(LocalUserId, PartyId, PartyInfo, LocalMember, false);
	if (PartyInfo.IsValid())
	{
		if (LocalMember.IsValid())
		{
			if (PartyInfo->IsLeader(LocalMember->UserId.Get()))
			{
				const FPendingPromotionOp* PendingOp = PendingPromoteOps.Find(PartyId.ToString());
				if (!PendingOp)
				{
					if (TargetMemberId != LocalUserId)
					{
						const TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PartyInfo->GetMember(TargetMemberId, false);
						if (TargetMember.IsValid() && TargetMember->MemberState == EMemberState::Active)
						{
							FPartyMemberPromoteRequestMessageMcp PromoteMessage(PartyId.ToString());
							PromoteMessage.ActionTargetUserId = TargetMemberId.ToString();
							if (SendXmppMessage(LocalUserId, LocalUserId, PromoteMessage, GetLocalUserXmppResource(McpSubsystem, LocalUserId)))
							{
								FPendingPromotionOp NewPendingOp(LocalMember->UserId, PartyInfo->PartyId, Delegate);
								NewPendingOp.NewLeaderId = TargetMemberId.AsShared();
								PendingPromoteOps.Add(PartyId.ToString(), NewPendingOp);

								UE_LOG_ONLINEPARTY(Verbose, TEXT("PromoteMember request success. user=%s"), *LocalUserId.ToDebugString());
								return true;
							}
							else
							{
								Result = EPromoteMemberCompletionResult::MessagingFailure;
								ErrorStr = FString::Printf(TEXT("failed to send a xmpp message promoting user %s to leader of party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
							}
						}
						else
						{
							Result = EPromoteMemberCompletionResult::TargetNotMember;
							ErrorStr = FString::Printf(TEXT("Attempted to promote non-member user %s to leader of party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
						}
					}
					else
					{
						Result = EPromoteMemberCompletionResult::TargetIsSelf;
						ErrorStr = FString::Printf(TEXT("Leader attempted to promote self to leader."));
					}
				}
				else
				{
					Result = EPromoteMemberCompletionResult::PromotionAlreadyPending;
					ErrorStr = FString::Printf(TEXT("Attempted to promote user %s to leader of party %s for which a promotion is pending"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
				}
			}
			else
			{
				Result = EPromoteMemberCompletionResult::LocalMemberNotLeader;
				ErrorStr = FString::Printf(TEXT("Non-leader attempted to promote user %s to leader of party %s"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
			}
		}
		else
		{
			Result = EPromoteMemberCompletionResult::LocalMemberNotMember;
			ErrorStr = FString::Printf(TEXT("Attempted to promote user %s to leader of party %s that the local user is not a member of"), *TargetMemberId.ToDebugString(), *PartyId.ToDebugString());
		}
	}
	else
	{
		Result = EPromoteMemberCompletionResult::UnknownParty;
		ErrorStr = FString::Printf(TEXT("Cannot find party info associated with party %s"), *PartyId.ToDebugString());
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("PromoteMember request failure. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserId, PartyId, TargetMemberId, Result);

	return false;
}

bool FOnlinePartySystemMcp::UpdatePartyData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnlinePartyData& PartyData)
{
	FString ErrorStr;
	TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestLeadership(LocalUserId, PartyId);
	if (PartyInfo.IsValid())
	{
		for (const TPair<FString, FVariantData>& Pair : PartyData.GetKeyValAttrs())
		{
			PartyInfo->PartyData->SetAttribute(Pair.Key, Pair.Value);
		}
		PartyInfo->bHasPartyDataChanged = true;
		UE_LOG_ONLINEPARTY(Verbose, TEXT("UpdatePartyData request success. user=%s"), *LocalUserId.ToDebugString());
		return true;
	}
	else
	{
		ErrorStr = TEXT("Unknown party or not leader");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("UpdatePartyData request failure. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	}
	return false;
}

bool FOnlinePartySystemMcp::UpdatePartyMemberData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FOnlinePartyData& PartyMemberData)
{
	FString ErrorStr;
	if (McpSubsystem->IsLocalPlayer(LocalUserId))
	{
		TSharedPtr<FOnlinePartyMcp> PartyInfo;
		TSharedPtr<FOnlinePartyMemberMcp> Member;
		if (GetPartyInfoAndMember(LocalUserId, PartyId, PartyInfo, Member, false))
		{
			for (const TPair<FString, FVariantData>& Pair : PartyMemberData.GetKeyValAttrs())
			{
				Member->MemberData->SetAttribute(Pair.Key, Pair.Value);
			}
			Member->MemberDataChangedSyncCount++;
			UE_LOG_ONLINEPARTY(Verbose, TEXT("UpdatePartyMemberData request success. user=%s"), *LocalUserId.ToDebugString());
			return true;
		}
		else
		{
			ErrorStr = TEXT("Unknown party or not a member");
		}
	}
	else
	{
		ErrorStr = TEXT("cannot update the data for a remote player");
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("UpdatePartyMemberData request failure. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	return false;
}

bool FOnlinePartySystemMcp::IsMemberLeader(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		return (*Party)->IsLeader(MemberId);
	}
	return false;
}

uint32 FOnlinePartySystemMcp::GetPartyMemberCount(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		return (*Party)->GetMemberCount(false);
	}
	return 0;
}

TSharedPtr<const FOnlineParty> FOnlinePartySystemMcp::GetParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		return *Party;
	}
	return nullptr;
}

TSharedPtr<const FOnlineParty> FOnlinePartySystemMcp::GetParty(const FUniqueNetId& LocalUserId, const FOnlinePartyTypeId& PartyTypeId) const
{
	for (auto PartyPairIterator = PartyIdToPartyMap.CreateConstIterator(); PartyPairIterator; ++PartyPairIterator)
	{
		const TSharedRef<FOnlinePartyMcp>& Party = PartyPairIterator.Value();
		if (Party->PartyTypeId == PartyTypeId && Party->State != EPartyState::Disconnected && Party->State != EPartyState::CleanUp)
		{
			return Party;
		}
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMember> FOnlinePartySystemMcp::GetPartyMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		const TSharedPtr<FOnlinePartyMemberMcp> Member = (*Party)->GetMember(MemberId);
		if (Member.IsValid())
		{
			if (Member->MemberState <= EMemberState::Disconnected && !Member->GetSanitizingDisplayName())
			{
				return Member;
			}
		}
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyData> FOnlinePartySystemMcp::GetPartyData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		return (*Party)->PartyData;
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyData> FOnlinePartySystemMcp::GetPartyMemberData(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId) const
{
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		const TSharedPtr<FOnlinePartyMemberMcp> Member = (*Party)->GetMember(MemberId);
		if (Member.IsValid())
		{
			if (Member->MemberState <= EMemberState::Disconnected && !Member->GetSanitizingDisplayName())
			{
				return Member->MemberData;
			}
		}
	}
	return nullptr;
}

TSharedPtr<IOnlinePartyJoinInfo> FOnlinePartySystemMcp::GetAdvertisedParty(const FUniqueNetId& LocalUserId, const FUniqueNetId& UserId, const FOnlinePartyTypeId PartyTypeId) const
{
	if (!McpSubsystem->GetPresenceInterface().IsValid())
	{
		return nullptr;
	}

	TSharedPtr<FOnlineUserPresence> UserPresence;
	if (McpSubsystem->GetPresenceInterface()->GetCachedPresenceForApp(LocalUserId, UserId, McpSubsystem->GetAppId(), UserPresence) != EOnlineCachedResult::Success || !UserPresence.IsValid())
	{
		return nullptr;
	}

	FPresenceKey AttributeId = FString::Printf(TEXT("%s.%d"), *JoinInfoDataAttributeId, PartyTypeId.GetValue());
	FVariantData* Attribute = UserPresence->Status.Properties.Find(AttributeId);
	if (!Attribute)
	{
		return nullptr;
	}

	FString JsonData;
	Attribute->GetValue(JsonData);

	TSharedRef<FOnlinePartyJoinInfoMcp> Result = MakeShared<FOnlinePartyJoinInfoMcp>();
	Result->FromJson(JsonData);

	return Result;
}

bool FOnlinePartySystemMcp::GetJoinedParties(const FUniqueNetId& LocalUserId, TArray<TSharedRef<const FOnlinePartyId>>& OutPartyIdArray) const
{
	OutPartyIdArray.Reset();

	for (auto It = PartyIdToPartyMap.CreateConstIterator(); It; ++It)
	{
		const TSharedRef<FOnlinePartyMcp>& Party = It.Value();
		if (Party->IsMember(LocalUserId))
		{
			OutPartyIdArray.Add(Party->PartyId);
		}
	}
	return true;
}

bool FOnlinePartySystemMcp::GetPartyMembers(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<FOnlinePartyMember>>& OutPartyMembersArray) const
{
	OutPartyMembersArray.Reset();
	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		for (const TPair<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyMemberMcp>>& MemberPair : (*Party)->Members)
		{
			if (MemberPair.Value->MemberState <= EMemberState::Disconnected && !MemberPair.Value->GetSanitizingDisplayName())
			{
				OutPartyMembersArray.Add(MemberPair.Value);
			}
		}
		return true;
	}
	return false;
}

bool FOnlinePartySystemMcp::GetPendingInvites(const FUniqueNetId& LocalUserId, TArray<TSharedRef<IOnlinePartyJoinInfo>>& OutPendingInvitesArray) const
{
	OutPendingInvitesArray.Reset();
	const FInviteArray* UserInvites = PendingInvites.Find(LocalUserId.ToString());
	if (UserInvites)
	{
		for (const TSharedRef<FOnlinePartyJoinInfoMcp>& Invite : UserInvites->Invites)
		{
			OutPendingInvitesArray.Add(Invite);
		}
	}
	return true;
}

bool FOnlinePartySystemMcp::GetPendingJoinRequests(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<IOnlinePartyPendingJoinRequestInfo>>& OutPendingJoinRequestArray) const
{
	OutPendingJoinRequestArray.Reset();

	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		for (const auto& Pair : (*Party)->PendingJoinRequests)
		{
			OutPendingJoinRequestArray.Add(Pair.Value);
		}
		return true;
	}
	return false;
}

bool FOnlinePartySystemMcp::GetPendingInvitedUsers(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TArray<TSharedRef<const FUniqueNetId>>& OutPendingInvitedUserArray) const
{
	OutPendingInvitedUserArray.Reset();

	const TSharedRef<FOnlinePartyMcp>* Party = PartyIdToPartyMap.Find(PartyId.ToString());
	if (Party)
	{
		for (const TSharedRef<const FUniqueNetId>& PendingInvite : (*Party)->SentInviteUserIdArray)
		{
			OutPendingInvitedUserArray.Add(PendingInvite);
		}
		return true;
	}
	return false;
}

FString FOnlinePartySystemMcp::MakeJoinInfoJson(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId)
{
	const TSharedPtr<FOnlinePartyMcp> Party = FindPartyAndTestLeadership(LocalUserId, PartyId);
	if (Party.IsValid())
	{
		const FOnlinePartyJoinInfoMcp JoinInfo(LocalUserId, McpSubsystem->GetAppId(), FString::Printf(TEXT("%d"), GetBuildUniqueId()), *Party);
		return JoinInfo.ToJson();
	}

	return FString();
}

TSharedPtr<IOnlinePartyJoinInfo> FOnlinePartySystemMcp::MakeJoinInfoFromJson(const FString& JoinInfoJson)
{
	TSharedRef<FOnlinePartyJoinInfoMcp> JoinInfo = MakeShared<FOnlinePartyJoinInfoMcp>();
	JoinInfo->FromJson(JoinInfoJson);
	return JoinInfo;
}

FString FOnlinePartySystemMcp::MakeTokenFromJoinInfo(const IOnlinePartyJoinInfo& JoinInfo) const
{
	return static_cast<const FOnlinePartyJoinInfoMcp&>(JoinInfo).ToToken();
}

TSharedRef<IOnlinePartyJoinInfo> FOnlinePartySystemMcp::MakeJoinInfoFromToken(const FString& Token) const
{
	return InternalMakeJoinInfoFromToken(Token);
}

TSharedPtr<IOnlinePartyJoinInfo> FOnlinePartySystemMcp::ConsumePendingCommandLineInvite()
{
	if (!bHasCommandLineInviteBeenExternallyConsumed)
	{
		bHasCommandLineInviteBeenExternallyConsumed = true;
		return CommandLineInvite;
	}
	return nullptr;
}

void FOnlinePartySystemMcp::DumpPartyState()
{
	UE_LOG_ONLINEPARTY(Display, TEXT("PARTY INFO:"));

	IOnlineIdentityPtr IdentityInt = McpSubsystem->GetIdentityInterface();
	if (IdentityInt.IsValid())
	{
		UE_LOG_ONLINEPARTY(Display, TEXT("Known parties: %d"), PartyIdToPartyMap.Num());
		for (auto It = PartyIdToPartyMap.CreateIterator(); It; ++It)
		{
			UE_LOG_ONLINEPARTY(Display, TEXT("   Party Id %s:"), *It.Key().ToString());
			UE_LOG_ONLINEPARTY(Display, TEXT("       %s"), *It.Value()->DumpState());
		}

		if (PendingCreateOps.Num())
		{
			UE_LOG_ONLINEPARTY(Display, TEXT("Pending Create Ops %d:"), PendingCreateOps.Num());
			DumpPendingOps(PendingCreateOps);
		}

		if (PendingJoinOps.Num())
		{
			UE_LOG_ONLINEPARTY(Display, TEXT("Pending Join Ops %d:"), PendingJoinOps.Num());
			DumpPendingOps(PendingJoinOps);
		}

		if (PendingLeaveOps.Num())
		{
			UE_LOG_ONLINEPARTY(Display, TEXT("Pending Leave Ops %d:"), PendingLeaveOps.Num());
			DumpPendingOps(PendingLeaveOps);
		}

		for (int LocalPlayerNum = 0; LocalPlayerNum < MAX_LOCAL_PLAYERS; ++LocalPlayerNum)
		{
			TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(LocalPlayerNum);
			if (!UserId.IsValid()) continue;

			UE_LOG_ONLINEPARTY(Display, TEXT("Player %s:"), *UserId->ToDebugString());
			UE_LOG_ONLINEPARTY(Display, TEXT("   Outstanding invites:"));

			TArray<TSharedRef<IOnlinePartyJoinInfo>> OutstandingInvites;
			GetPendingInvites(*UserId, OutstandingInvites);
			for (const TSharedRef<IOnlinePartyJoinInfo>& Invite : OutstandingInvites)
			{
				UE_LOG_ONLINEPARTY(Display, TEXT("      From UserId: %s PartyId: %s"), *Invite->GetLeaderDisplayName(), *Invite->GetPartyId()->ToDebugString());
			}

			UE_LOG_ONLINEPARTY(Display, TEXT("   Joined Parties:"));
			TArray<TSharedRef<const FOnlinePartyId>> JoinedParties;
			GetJoinedParties(*UserId, JoinedParties);
			for (const TSharedRef<const FOnlinePartyId>& PartyId : JoinedParties)
			{
				UE_LOG_ONLINEPARTY(Display, TEXT("      Party: %s"), *PartyId->ToDebugString());
				TSharedPtr<const FOnlinePartyMcp> Party = StaticCastSharedPtr<const FOnlinePartyMcp>(GetParty(*UserId, *PartyId));
				if (Party.IsValid())
				{
					UE_LOG_ONLINEPARTY(Display, TEXT("         %s"), *Party->DumpState());
					UE_LOG_ONLINEPARTY(Display, TEXT("         %s"), *ToDebugString(*Party->Config));

					TSharedPtr<FOnlinePartyData> PartyData = GetPartyData(*UserId, *PartyId);
					if (PartyData.IsValid())
					{
						UE_LOG_ONLINEPARTY(Display, TEXT("         Data:%s"), *ToDebugString(*PartyData));
					}
					else
					{
						UE_LOG_ONLINEPARTY(Display, TEXT("         Invalid Party Data!"));
					}

					TArray<TSharedRef<FOnlinePartyMember>> PartyMembers;
					if (GetPartyMembers(*UserId, *PartyId, PartyMembers))
					{
						for (int Index = 0; Index < PartyMembers.Num(); ++Index)
						{
							TSharedRef<FOnlinePartyMemberMcp> MemberMcp = StaticCastSharedRef<FOnlinePartyMemberMcp>(PartyMembers[Index]);
							UE_LOG_ONLINEPARTY(Display, TEXT("      [%d] %s(%s)"), Index, *MemberMcp->GetDisplayName(), *MemberMcp->GetUserId()->ToDebugString());
							UE_LOG_ONLINEPARTY(Display, TEXT("      State: %s"), LexToString(MemberMcp->MemberState));

							TSharedPtr<FOnlinePartyData> MemberData = GetPartyMemberData(*UserId, *PartyId, *MemberMcp->GetUserId());
							if (MemberData.IsValid())
							{
								UE_LOG_ONLINEPARTY(Display, TEXT("         MemberData:%s"), *ToDebugString(*MemberData));
							}
							else
							{
								UE_LOG_ONLINEPARTY(Display, TEXT("         Invalid Party Member Data!"));
							}
						}
					}
				}
				else
				{
					UE_LOG_ONLINEPARTY(Display, TEXT("         Invalid Party Info!"));
				}
			}

			TSharedPtr<IOnlinePartyJoinInfo> AdvertisedParty = GetAdvertisedParty(*UserId, *UserId, GetPrimaryPartyTypeId());
			if (AdvertisedParty.IsValid())
			{
				UE_LOG_ONLINEPARTY(Display, TEXT("   AdvertisedParty - %s"), *ToDebugString(*AdvertisedParty));
			}
		}
	}
}

FString GetLocalUserDisplayName(FOnlineSubsystemMcp* McpSubsystem, const FUniqueNetId& LocalUserId)
{
	const IOnlineSubsystem* PlatformSubsystem = IOnlineSubsystem::GetByPlatform(false);
	if (PlatformSubsystem)
	{
		FPlatformUserId PlatformUserId = McpSubsystem->GetMcpIdentityService()->GetPlatformUserIdFromUniqueNetId(LocalUserId);
		if (PlatformUserId != PLATFORMUSERID_NONE)
		{
			IOnlineIdentityPtr OnlineIdentityInt = PlatformSubsystem->GetIdentityInterface();
			if (OnlineIdentityInt.IsValid())
			{
				FString PlayerNickname = OnlineIdentityInt->GetPlayerNickname(PlatformUserId);
				if (!PlayerNickname.IsEmpty())
				{
					return PlayerNickname;
				}
			}
		}
	}

	return McpSubsystem->GetMcpIdentityService()->GetPlayerNickname(LocalUserId);
}

FString GetPlatformAuthType()
{
	const IOnlineSubsystem* PlatformSubsystem = IOnlineSubsystem::GetByPlatform(false);
	if (PlatformSubsystem)
	{
		IOnlineIdentityPtr OnlineIdentityInt = PlatformSubsystem->GetIdentityInterface();
		if (OnlineIdentityInt.IsValid())
		{
			return OnlineIdentityInt->GetAuthType().ToLower();
		}
	}
	return FString();
}

void FOnlinePartySystemMcp::Tick(float DeltaTime)
{
	const TSharedPtr<const FUniqueNetId> LocalUserId = McpSubsystem->GetMcpIdentityService()->GetUniquePlayerId(0);
	TSharedPtr<FUserOnlineAccount> UserAccount = nullptr;
	if (LocalUserId.IsValid())
	{
		UserAccount = McpSubsystem->GetMcpIdentityService()->GetUserAccount(*LocalUserId);
	}

	if (PendingCreateOps.Num() + PendingJoinOps.Num() + PendingLeaveOps.Num() + PendingKickOps.Num() > 0)
	{
		if (UserAccount.IsValid())
		{
			if (PendingCreateResponseTimeout > 0.0f)
			{
				for (auto PartyInfoIterator = PendingCreateOps.CreateIterator(); PartyInfoIterator; ++PartyInfoIterator)
				{
					PartyInfoIterator.Value().RunningTime += FMath::Min(DeltaTime, 1.0f);
					if (PartyInfoIterator.Value().RunningTime >= PendingCreateResponseTimeout)
					{
						PartyInfoIterator.Value().CompletionDelegate.ExecuteIfBound(*PartyInfoIterator.Value().LocalUserId, PartyInfoIterator.Value().PartyId, ECreatePartyCompletionResult::NoResponse);
						UE_LOG_ONLINEPARTY(Display, TEXT("Party create response timeout. party=%s user=%s"), *PartyInfoIterator.Key(), *LocalUserId->ToDebugString());
						PartyIdToPartyMap.Remove(PartyInfoIterator.Key());
						PartyInfoIterator.RemoveCurrent();
					}
				}
			}

			if (PendingJoinResponseTimeout > 0.0f)
			{
				for (auto PartyInfoIterator = PendingJoinOps.CreateIterator(); PartyInfoIterator; ++PartyInfoIterator)
				{
					PartyInfoIterator.Value().RunningTime += FMath::Min(DeltaTime, 1.0f);
					if (PartyInfoIterator.Value().RunningTime >= PendingJoinResponseTimeout)
					{
						PartyInfoIterator.Value().CompletionDelegate.ExecuteIfBound(*PartyInfoIterator.Value().LocalUserId, *PartyInfoIterator.Value().PartyId, EJoinPartyCompletionResult::NoResponse, 0);
						UE_LOG_ONLINEPARTY(Display, TEXT("Party join response timeout. party=%s user=%s"), *PartyInfoIterator.Key(), *LocalUserId->ToDebugString());
						// PartyIdToPartyMap.Remove(PartyInfoIterator.Key()); // Cleanup later down the line
						PartyInfoIterator.RemoveCurrent();
					}
				}
			}

			if (PendingLeaveResponseTimeout > 0.0f)
			{
				for (auto PartyInfoIterator = PendingLeaveOps.CreateIterator(); PartyInfoIterator; ++PartyInfoIterator)
				{
					PartyInfoIterator.Value().RunningTime += FMath::Min(DeltaTime, 1.0f);
					if (PartyInfoIterator.Value().RunningTime >= PendingLeaveResponseTimeout)
					{
						PartyInfoIterator.Value().CompletionDelegate.ExecuteIfBound(*PartyInfoIterator.Value().LocalUserId, *PartyInfoIterator.Value().PartyId, ELeavePartyCompletionResult::NoResponse);
						UE_LOG_ONLINEPARTY(Display, TEXT("Party leave response timeout. party=%s user=%s"), *PartyInfoIterator.Key(), *LocalUserId->ToDebugString());
						// PartyIdToPartyMap.Remove(PartyInfoIterator.Key()); // Cleanup later down the line
						PartyInfoIterator.RemoveCurrent();
					}
				}
			}


			if (PendingKickResponseTimeout > 0.0f)
			{
				for (auto PartyInfoIterator = PendingKickOps.CreateIterator(); PartyInfoIterator; ++PartyInfoIterator)
				{
					for (auto PartyKickOpsIt = PartyInfoIterator.Value().CreateIterator(); PartyKickOpsIt; ++PartyKickOpsIt)
					{
						PartyKickOpsIt.Value().RunningTime += FMath::Min(DeltaTime, 1.0f);
						if (PartyKickOpsIt.Value().RunningTime >= PendingKickResponseTimeout)
						{
							PartyKickOpsIt.Value().CompletionDelegate.ExecuteIfBound(*PartyKickOpsIt.Value().LocalUserId, *PartyKickOpsIt.Value().PartyId, FUniqueNetIdString(PartyKickOpsIt.Key()), EKickMemberCompletionResult::NoResponse);
							UE_LOG_ONLINEPARTY(Display, TEXT("Party kick response timeout. party=%s user=%s"), *PartyInfoIterator.Key(), *LocalUserId->ToDebugString());
							TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(FOnlinePartyMcpIdString(PartyInfoIterator.Key()));
							if (PartyInfo) (*PartyInfo)->Members.Remove(PartyKickOpsIt.Key());
							PartyKickOpsIt.RemoveCurrent();
						}
					}
				}
			}
		}
		else
		{
			PendingCreateOps.Reset();
			PendingJoinOps.Reset();
			PendingLeaveOps.Reset();
			PendingKickOps.Reset();
		}
	}

	TArray<TSharedRef<const FOnlinePartyId>> PartyIdsToRemove;

	for (auto PartyInfoIterator = PartyIdToPartyMap.CreateIterator(); PartyInfoIterator; ++PartyInfoIterator)
	{
		const TSharedRef<FOnlinePartyMcp>& PartyInfo = PartyInfoIterator.Value();

		TSharedPtr<FOnlinePartyMemberMcp> LocalMember = nullptr;

		if (LocalUserId.IsValid())
		{
			LocalMember = PartyInfo->GetMember(*LocalUserId, false);
		}

		if (PartyInfo->State == EPartyState::Active)
		{
			if (UserAccount.IsValid())
			{
				if (PartyInfo->bHasPartyDataChanged && PartyInfo->bIsConnected)
				{
					FPartyDataMessageMcp DataMessage(PartyInfo->PartyId->ToString());
					if (OSSConsoleVariables::CVarUseDirtyOptimization.GetValueOnGameThread())
					{
						PartyInfo->PartyData->ToJsonDirty(DataMessage.Payload);
					}
					else
					{
						PartyInfo->PartyData->ToJsonFull(DataMessage.Payload);
					}
					PartyInfo->PartyData->OnPacketSent(DataMessage.Payload.Len(), PartyInfo->GetMemberCount(true), true);
					if (SendXmppMessageToParty(*LocalUserId, *PartyInfo, DataMessage, true, FUniqueNetIdString()))
					{
						PartyInfo->bHasPartyDataChanged = false;
						PartyInfo->PartyData->ClearDirty();
					}
					else
					{
						UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::Tick - Failed to send party data. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());
					}
				}

				if (LocalMember.IsValid())
				{
					// If we have pending local changes, trigger callbacks
					if (LocalMember->MemberDataChangedSyncCount != LocalMember->LocalMemberDataChangeSyncCount)
					{
						TriggerOnPartyMemberDataReceivedDelegates(*LocalUserId, *PartyInfo->PartyId, *LocalUserId, LocalMember->MemberData);
						LocalMember->LocalMemberDataChangeSyncCount = LocalMember->MemberDataChangedSyncCount;
					}

					// If we have remote changes, send updated data to the server
					if (PartyInfo->bIsConnected && LocalMember->MemberDataChangedSyncCount != LocalMember->RemoteMemberDataChangeSyncCount)
					{
						FPartyMemberDataMessageMcp Message(PartyInfo->PartyId->ToString());
						if (OSSConsoleVariables::CVarUseDirtyOptimization.GetValueOnGameThread())
						{
							LocalMember->MemberData->ToJsonDirty(Message.Payload);
						}
						else
						{
							LocalMember->MemberData->ToJsonFull(Message.Payload);
						}
						LocalMember->MemberData->OnPacketSent(Message.Payload.Len(), PartyInfo->GetMemberCount(true), true);
						if (SendXmppMessageToParty(*LocalUserId, *PartyInfo, Message, true, FUniqueNetIdString()))
						{
							LocalMember->RemoteMemberDataChangeSyncCount = LocalMember->MemberDataChangedSyncCount;
							LocalMember->MemberData->ClearDirty();
						}
						else
						{
							UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::Tick - Failed to send member data. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());
						}
					}
				}

				if (PartyInfo->Config->bChatEnabled)
				{
					if (PartyInfo->MucRoomConnectionState == EMucRoomConnectionState::NotConnected && PartyInfo->ActiveMemberCount(true) > 1)
					{
						if (PartyInfo->LeaderId.IsValid() && *PartyInfo->LeaderId == *LocalUserId)
						{
							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::Tick - Creating Muc room. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());

							McpSubsystem->GetChatInterface()->CreateRoom(*LocalUserId, PartyInfo->RoomId, GetLocalUserDisplayName(McpSubsystem, *LocalUserId), FChatRoomConfig());
							PartyInfo->MucRoomConnectionState = EMucRoomConnectionState::Connecting;
						}
						else if (PartyInfo->HasMucRoom())
						{
							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::Tick - Joining Muc room. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());

							McpSubsystem->GetChatInterface()->JoinPublicRoom(*LocalUserId, PartyInfo->RoomId, GetLocalUserDisplayName(McpSubsystem, *LocalUserId), FChatRoomConfig());
							PartyInfo->MucRoomConnectionState = EMucRoomConnectionState::Connecting;
						}
					}
				}

				for (const TPair<FOnlinePartyMemberMcpIdString, TSharedRef<FOnlinePartyMemberMcp>>& MemberPair : PartyInfo->Members)
				{
					const TSharedRef<FOnlinePartyMemberMcp>& PartyMember = MemberPair.Value;
					if (PartyMember->GetUserId() != LocalUserId && PartyMember->MemberState == EMemberState::Pending)
					{
						PartyMember->ElapsedTimeSinceLastStateChange += FMath::Min(DeltaTime, 1.0f);
						if (PendingJoinRequestTimeout > 0.0f)
						{
							if (PartyMember->ElapsedTimeSinceLastStateChange >= PendingJoinRequestTimeout)
							{
								UE_LOG_ONLINEPARTY(Display, TEXT("FOnlinePartySystemMcp::Tick - Party join request timeout. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *PartyMember->GetUserId()->ToDebugString());

								// NOTE: This does not seem safe, since we're modifying the collection while iterating over it, but decomp does it
								int NumRemoved = PartyInfo->Members.Remove(MemberPair.Key);
								ensure(NumRemoved == 1);
							}
						}
					}
				}
			}
		}
		else
		{
			if (PartyInfo->State == EPartyState::Disconnected || PartyInfo->State == EPartyState::CleanUp)
			{
				if (PartyInfo->Config->bShouldRemoveOnDisconnection)
				{
					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::Tick - Moved disconnected party to cleanup state. party=%s"), *PartyInfo->PartyId->ToDebugString());
					PartyInfo->State = EPartyState::CleanUp;
				}

				if (PartyInfo->State == EPartyState::CleanUp)
				{
					if (UserAccount.IsValid() && PartyInfo->MucRoomConnectionState != EMucRoomConnectionState::NotConnected)
					{
						ensure(PartyInfo->Config->bChatEnabled);
						if (McpSubsystem->GetChatInterface()->ExitRoom(*LocalUserId, PartyInfo->RoomId))
						{
							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::Tick - Initiated exit from MUC room. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());
						}
						else
						{
							UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::Tick - Failed to initiate exit from MUC room. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());
						}
					}

					PartyIdsToRemove.Add(PartyInfo->PartyId);
				}
			}

			if (PartyInfo->State == EPartyState::Reconnecting && UserAccount.IsValid())
			{
				PartyInfo->bIsConnected = true;
				FString ErrorString;
				if (InternalUpdateParty(*LocalUserId, *PartyInfo, ErrorString))
				{
					PartyInfo->State = EPartyState::Active;
				}
				else
				{
					UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::Tick - Failed to update reconnecting party. party=%s user=%s"), *PartyInfo->PartyId->ToDebugString(), *LocalUserId->ToDebugString());
				}
			}
		}

		if (PartyIdsToRemove.Contains(PartyInfo->PartyId))
		{
			continue;
		}

		TArray<TSharedRef<const FUniqueNetId>> MemberToRemoveArray;
		for (auto MemberPairIterator = PartyInfo->Members.CreateIterator(); MemberPairIterator; ++MemberPairIterator)
		{
			const TSharedRef<FOnlinePartyMemberMcp>& PartyMember = MemberPairIterator.Value();
			PartyMember->ElapsedTimeSinceLastStateChange += FMath::Min(DeltaTime, 1.0f);
			if (PartyMember->MemberState == EMemberState::Disconnecting)
			{
				if (PartyMember->ElapsedTimeSinceLastStateChange < DisconnectingToDisconnectedTimeout)
				{
					if (PartyInfo->State == EPartyState::Reconnecting)
					{
						FString ErrorString;
						if (InternalUpdateParty(*LocalUserId, *PartyInfo, ErrorString))
						{
							PartyInfo->State = EPartyState::Active;
						}
					}
				}
				else
				{
					PartyMember->ElapsedTimeSinceLastStateChange = 0.0;
					PartyMember->MemberPreviousState = PartyMember->MemberState;
					if (!PartyInfo->Config->bShouldRemoveOnDisconnection)
					{
						PartyMember->MemberState = EMemberState::Removed;
					}
					else
					{
						PartyMember->MemberState = EMemberState::Disconnected;
					}
				}
			}

			if (PartyMember->MemberState == EMemberState::Left || PartyMember->MemberState == EMemberState::Kicked || PartyMember->MemberState == EMemberState::Removed)
			{
				PartyMember->MemberPreviousState = PartyMember->MemberState;
				PartyMember->MemberState = EMemberState::CleanUp;
				PartyMember->ElapsedTimeSinceLastStateChange = 0.0;
			}

			if (PartyMember->MemberState == EMemberState::CleanUp)
			{
				MemberToRemoveArray.Add(PartyMember->GetUserId());
			}
		}

		for (auto MemberUserIdIterator = MemberToRemoveArray.CreateIterator(); MemberUserIdIterator; ++MemberUserIdIterator)
		{
			InternalCleanUpPartyMember(*LocalUserId, *PartyInfo, MemberUserIdIterator->Get());
		}
	}

	for (int32 Index = 0; Index < PartyIdsToRemove.Num(); ++Index)
	{
		const TSharedRef<const FOnlinePartyId>& PartyId = PartyIdsToRemove[Index];
		PartyIdToPartyMap.Remove(PartyId->ToString());
		if (UserAccount.IsValid())
		{
			TriggerOnPartyExitedDelegates(*LocalUserId, *PartyId);
		}
	}
}

bool FOnlinePartySystemMcp::InternalCreateParty(const FUniqueNetId& LocalUserId, const FString& PartyIdString, const TSharedRef<FOnlinePartyMcp>& InPartyInfo, const FOnCreatePartyComplete& Delegate)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::InternalCreateParty - entered - user=%s"), *LocalUserId.ToDebugString());

	FString ErrorStr;
	bool bCreateNewParty = false;

	ECreatePartyCompletionResult ErrorCode = ECreatePartyCompletionResult::UnknownInternalFailure;

	TSharedRef<FOnlinePartyMcp>* ExistingInfo = PartyIdToPartyMap.Find(PartyIdString);
	if (ExistingInfo)
	{
		TSharedPtr<FOnlinePartyMemberMcp> ExistingMember = (*ExistingInfo)->GetMember(LocalUserId);
		if (!ExistingMember.IsValid() || ExistingMember->GetSanitizingDisplayName())
		{
			PartyIdToPartyMap.Remove(PartyIdString);
			bCreateNewParty = true;
			UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::InternalCreateParty user=%s warning= PartyInfo found for PartyId %s but user is not in party."), *LocalUserId.ToDebugString(), *PartyIdString);
		}
		else
		{
			ErrorCode = ECreatePartyCompletionResult::AlreadyInParty;
			ErrorStr = FString::Printf(TEXT("You are already a member of party %s"), *PartyIdString);
		}
	}
	else
	{
		TSharedPtr<const FOnlineParty> TempParty = GetParty(LocalUserId, InPartyInfo->PartyTypeId);
		if (TempParty.IsValid() && TempParty->State != EPartyState::Disconnected && TempParty->State != EPartyState::CleanUp)
		{
			ErrorCode = ECreatePartyCompletionResult::AlreadyInPartyOfSpecifiedType;
			ErrorStr = FString::Printf(TEXT("You are already in a party of type %d (id %s)"), TempParty->PartyTypeId.GetValue(), *TempParty->PartyId->ToString());
		}
		else
		{
			bCreateNewParty = true;
		}
	}

	if (bCreateNewParty)
	{
		const TSharedRef<FOnlinePartyMcp> PartyInfo = PartyIdToPartyMap.Add(PartyIdString, InPartyInfo);
		PartyInfo->State = EPartyState::Active;
		PartyInfo->LeaderId = MakeShared<FUniqueNetIdString>(LocalUserId.ToString());

		const FString PartyIdDebugString = PartyInfo->PartyId->ToString();
		const FString LocalUserIdString = LocalUserId.ToString();
		const FString LocalUserDisplayNameString = GetLocalUserDisplayName(McpSubsystem, LocalUserId);
		const FString PlatformAuthType = GetPlatformAuthType();

		FString LocalUserXmppResource = "";
		const TSharedPtr<IXmppConnection> Connection = McpSubsystem->GetXmppConnection(LocalUserId);
		if (Connection.IsValid())
		{
			LocalUserXmppResource = Connection->GetUserJid().Resource;
		}

		PartyInfo->Members.Add(LocalUserIdString, MakeShared<FOnlinePartyMemberMcp>(LocalUserIdString, LocalUserDisplayNameString, LocalUserDisplayNameString, PlatformAuthType, LocalUserXmppResource, EMemberState::Active));


		ConvertPartyIdStringToRoomId(PartyIdDebugString, PartyInfo->RoomId);
		PublishPartyInfoToPresence(LocalUserId, *PartyInfo);

		Delegate.ExecuteIfBound(LocalUserId, PartyInfo->PartyId, ECreatePartyCompletionResult::Succeeded);

		if (Connection.IsValid() && Connection->Messages().IsValid())
		{
			PartyInfo->bIsConnected = true;
		}

		UE_LOG_ONLINEPARTY(Verbose, TEXT("CreateParty request success. user=%s party=%s"), *LocalUserId.ToDebugString(), *PartyIdDebugString);

		return true;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("CreateParty request failed. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserId, nullptr, ErrorCode);
	return false;
}

bool FOnlinePartySystemMcp::InternalUpdateParty(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, FString& ErrorString)
{
	ensure(PartyInfo.IsLeader(LocalUserId));
	ensure(PartyInfo.Config->MaxMembers >= PartyInfo.GetMemberCount(true));

	PublishPartyInfoToPresence(LocalUserId, PartyInfo);

	const FPartyUpdatePartyConfigurationMessageMcp UpdateMessage(PartyInfo);
	if (SendXmppMessageToParty(LocalUserId, PartyInfo, UpdateMessage, false, FUniqueNetIdString()))
	{
		return true;
	}
	else
	{
		ErrorString = FString::Printf(TEXT("Failed to send message to party"));
		return false;
	}
}

bool FOnlinePartySystemMcp::InternalCleanUpPartyMember(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, const FUniqueNetId& CleanUpUserId)			// 2375
{
	FString ErrorStr;
	TSharedPtr<FOnlinePartyMemberMcp> MemberToRemove = PartyInfo.GetMember(CleanUpUserId, true);

	bool bSuccess = false;
	if (PartyInfo.State != EPartyState::Active)
	{
		ErrorStr = TEXT("Party not in correct state");
	}
	else if (!MemberToRemove.IsValid())
	{
		ErrorStr = TEXT("Invalid member to remove");
	}
	else if (MemberToRemove->MemberState != EMemberState::CleanUp)
	{
		ErrorStr = TEXT("Member to remove is not in the right state");
	}
	else
	{
		PartyInfo.Members.Remove(CleanUpUserId.ToString());
		bool bPartyChanged = false;
		if (!PartyInfo.LeaderId.IsValid() || PartyInfo.LeaderId != MemberToRemove->UserId)
		{
			bPartyChanged = true;
		}
		else
		{
			const TSharedRef<const FUniqueNetId> NextLeaderId = PartyInfo.DetermineNextLeader();
			if (*NextLeaderId == LocalUserId)
			{
				PartyInfo.LeaderId = NextLeaderId;
				TriggerOnPartyMemberChangedDelegates(LocalUserId, *PartyInfo.PartyId, LocalUserId, EMemberChangedReason::Promoted);

				FPartyMemberPromotedMessageMcp PromoteMessage(PartyInfo.PartyId->ToString());
				PromoteMessage.PromotedMemberUserId = LocalUserId.ToString();
				if (SendXmppMessageToParty(LocalUserId, PartyInfo, PromoteMessage, true, FUniqueNetIdString()))
				{
					bPartyChanged = true;
				}
				else
				{
					ErrorStr = TEXT("messaging failure");
				}
			}
			else
			{
				bPartyChanged = true;
			}
		}

		EMemberExitedReason ExitedReason = EMemberExitedReason::Unknown;
		switch (MemberToRemove->MemberPreviousState)
		{
		case EMemberState::Left:
			ExitedReason = EMemberExitedReason::Left;
			break;
		case EMemberState::Removed:
			ExitedReason = EMemberExitedReason::Removed;
			break;
		case EMemberState::Kicked:
			ExitedReason = EMemberExitedReason::Kicked;
			break;
		}
		if (!MemberToRemove->bIsSanitizingDisplayName)
		{
			TriggerOnPartyMemberExitedDelegates(LocalUserId, *PartyInfo.PartyId, *MemberToRemove->GetUserId(), ExitedReason);
		}

		if (bPartyChanged)
		{
			if (PartyInfo.Members.Num() == 1)
			{
				PublishPartyInfoToPresence(LocalUserId, PartyInfo);
			}
			bSuccess = true;
		}
		else
		{
			bSuccess = false;
		}
	}

	if (bSuccess)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::InternalCleanUpPartyMember success. userId=%s partyId=%s"), *CleanUpUserId.ToDebugString(), *PartyInfo.PartyId->ToDebugString());
		return true;
	}
	else
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::InternalCleanUpPartyMember failure. userId=%s partyId=%s error=%s"), *CleanUpUserId.ToDebugString(), *PartyInfo.PartyId->ToDebugString(), *ErrorStr);
		return false;
	}
}

bool FOnlinePartySystemMcp::InternalJoinParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, FOnlinePartyTypeId PartyTypeId, const FUniqueNetId& LeaderId, const FString& AccessKey, const FOnJoinPartyComplete& Delegate)
{
	ensure(PartyId.IsValid() && LeaderId.IsValid() && !AccessKey.IsEmpty());
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::InternalJoinParty - started - userId=%s partyId=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());

	FString ErrorStr;
	bool bSuccess = false;

	EJoinPartyCompletionResult Result = EJoinPartyCompletionResult::UnknownInternalFailure;
	if (!PendingJoinOps.Contains(PartyId.ToString()))
	{
		if (PartyIdToPartyMap.Contains(PartyId.ToString()))
		{
			TSharedRef<FOnlinePartyMcp> Party = PartyIdToPartyMap[PartyId.ToString()];
			TSharedPtr<FOnlinePartyMemberMcp> ExistingMember = Party->GetMember(LocalUserId);
			if (ExistingMember.IsValid())
			{
				Result = EJoinPartyCompletionResult::AlreadyInParty;
				ErrorStr = FString::Printf(TEXT("You are already a member of party %s"), *PartyId.ToDebugString());
			}
			else
			{
				PartyIdToPartyMap.Remove(PartyId.ToString());
				UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::JoinParty user=%s warning= PartyInfo found for PartyId %s but user is not in party."), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());
			}
		}
		else
		{
			TSharedPtr<const FOnlinePartyMcp> ExistingPartyInfo = StaticCastSharedPtr<const FOnlinePartyMcp>(GetParty(LocalUserId, PartyTypeId));
			if (ExistingPartyInfo.IsValid())
			{
				Result = EJoinPartyCompletionResult::AlreadyInPartyOfSpecifiedType;
				ErrorStr = FString::Printf(TEXT("You are already in a party of type %d (id %s)"), ExistingPartyInfo->PartyTypeId.GetValue(), *ExistingPartyInfo->PartyId->ToString());
			}
			else
			{
				FPartyJoinRequestMessageMcp JoinRequestMessage(PartyId.ToString());
				JoinRequestMessage.AppId = McpSubsystem->GetAppId();
				JoinRequestMessage.BuildId = FString::Printf(TEXT("%d"), GetBuildUniqueId());
				JoinRequestMessage.AccessKey = AccessKey;
				JoinRequestMessage.DisplayName = GetLocalUserDisplayName(McpSubsystem, LocalUserId);
				JoinRequestMessage.Platform = GetPlatformAuthType();

				if (SendXmppMessage(LocalUserId, LeaderId, JoinRequestMessage, FString("")))
				{
					InternalRemoveInvitesByParty(LocalUserId, PartyId);
					TriggerOnPartyInvitesChangedDelegates(LocalUserId);
					TSharedPtr<FOnlinePartyMcp> NewPartyInfo = MakeShared<FOnlinePartyMcp>(McpSubsystem, PartyId.ToString(), PartyTypeId);
					NewPartyInfo->LeaderId = LeaderId.AsShared();
					NewPartyInfo->State = EPartyState::JoinPending;
					NewPartyInfo->AccessKey = AccessKey;
					PartyIdToPartyMap.Add(PartyId.ToString(), NewPartyInfo.ToSharedRef());

					FPendingJoinOp PendingOp(LocalUserId.AsShared(), PartyId.AsShared(), Delegate);
					PendingOp.LeaderId = NewPartyInfo->LeaderId.ToSharedRef();
					PendingOp.AccessKey = NewPartyInfo->AccessKey;
					PendingOp.NumRedirectsAttempted = 0;

					PendingJoinOps.Add(PartyId.ToString(), PendingOp);
					bSuccess = true;

					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::InternalJoinParty success. userId=%s partyId=%s"), *LocalUserId.ToDebugString(), *PartyId.ToDebugString());
				}
				else
				{
					ErrorStr = TEXT("Failed to send message");
				}
			}
		}
	}
	else
	{
		Result = EJoinPartyCompletionResult::AlreadyJoiningParty;
		ErrorStr = FString::Printf(TEXT("Attempting to join a party that already has a pending op for party %s"), *PartyId.ToDebugString());
	}

	if (!bSuccess)
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::InternalJoinParty request failed. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
		Delegate.ExecuteIfBound(LocalUserId, PartyId, Result, 0);
	}

	return bSuccess;
}

void FOnlinePartySystemMcp::InternalRemoveInvitesByParty(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId)
{
	if (PendingInvites.FindOrAdd(LocalUserId.ToString()).RemoveByPartyId(PartyId))
	{
		TriggerOnPartyInvitesChangedDelegates(LocalUserId);
	}
}

void FOnlinePartySystemMcp::InternalRemoveInvitesBySender(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId)
{
	if (PendingInvites.FindOrAdd(LocalUserId.ToString()).RemoveBySourceId(SenderUserId))
	{
		TriggerOnPartyInvitesChangedDelegates(LocalUserId);
	}
}

bool FOnlinePartySystemMcp::InternalLeaveParty(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo, const FOnLeavePartyComplete& Delegate)
{
	return false;
}

void FOnlinePartySystemMcp::ClearPartyInfoFromPresence(const FUniqueNetId& LocalUserId, const FOnlinePartyMcp& PartyInfo) const
{
	TSharedPtr<FOnlineUserPresence> CurrentPresence;
	McpSubsystem->GetPresenceInterface()->GetCachedPresence(LocalUserId, CurrentPresence);
	FOnlineUserPresenceStatus NewStatus;
	if (CurrentPresence.IsValid())
	{
		CurrentPresence->Status.Properties.Remove(FString::Printf(TEXT("%s.%d"), *JoinInfoDataAttributeId, PartyInfo.PartyTypeId.GetValue()));
		NewStatus = CurrentPresence->Status;
	}

	McpSubsystem->GetPresenceInterface()->SetPresence(LocalUserId, NewStatus);
}

void FOnlinePartySystemMcp::ClearAllPartyInfoFromPresence(const FUniqueNetId& LocalUserId) const
{
	TSharedPtr<FOnlineUserPresence> CurrentPresence;
	McpSubsystem->GetPresenceInterface()->GetCachedPresence(LocalUserId, CurrentPresence);
	FOnlineUserPresenceStatus NewStatus;
	if (CurrentPresence.IsValid())
	{
		for (auto PropertiesIt = CurrentPresence->Status.Properties.CreateIterator(); PropertiesIt; ++PropertiesIt)
		{
			if (PropertiesIt.Key().StartsWith(JoinInfoDataAttributeId))
			{
				PropertiesIt.RemoveCurrent();
			}
		}
		NewStatus = CurrentPresence->Status;
	}

	McpSubsystem->GetPresenceInterface()->SetPresence(LocalUserId, NewStatus);
}

void FOnlinePartySystemMcp::ConvertPartyIdStringToRoomId(const FString& PartyIdString, FXmppRoomId& RoomId)
{
	RoomId = "Party-" + PartyIdString;
}

bool FOnlinePartySystemMcp::ConvertRoomIdToPartyIdString(const FXmppRoomId& RoomId, FString& PartyIdString)
{
	return RoomId.Split(TEXT("Party-"), nullptr, &PartyIdString);
}

static uint32 AnyonePermissionMask = 0b0100; // EPermissionType::Anyone
static uint32 FriendPermissionMask = 0b0110; // EPermissionType::Anyone | EPermissionType::Friends
static uint32 LeaderPermissionMask = 0b0111; // EPermissionType::Anyone | EPermissionType::Friends | EPermissionType::Leader

FString FOnlinePartySystemMcp::InvalidPresenceString = TEXT("<null>");
FString FOnlinePartySystemMcp::JoinInfoDataAttributeId = TEXT("party.joininfodata");
FString FOnlinePartySystemMcp::AccessKeyAttributeId = TEXT("party.accesskey");
FString FOnlinePartySystemMcp::DisplayNameAttributeId = TEXT("party.displayname");
FString FOnlinePartySystemMcp::LeaderDisplayNameAttributeId = TEXT("party.leader.displayname");
FString FOnlinePartySystemMcp::LeaderUserIdAttributeId = TEXT("party.leader.userid");
FString FOnlinePartySystemMcp::NotAcceptingReasonAttributeId = TEXT("party.notacceptingreason");
FString FOnlinePartySystemMcp::PartyFlagsAttributeId = TEXT("party.partyflags");
FString FOnlinePartySystemMcp::PartyIdAttributeId = TEXT("party.partyid");
FString FOnlinePartySystemMcp::PartyTypeIdAttributeId = TEXT("party.partytpeid");

void FOnlinePartySystemMcp::PublishPartyInfoToPresence(const FUniqueNetId& LocalUserId, FOnlinePartyMcp& PartyInfo) const
{
	bool bSuccess = false;
	if (PartyInfo.Config->PresencePermissions == PartySystemPermissions::EPresencePermissions::DoNotPublish)
	{
		bSuccess = true;
	}
	else
	{
		TSharedPtr<FOnlineUserPresence> Presence;
		bool bIsLeader = false;
		bool bIsFriend = false;
		if (McpSubsystem->GetPresenceInterface()->GetCachedPresence(LocalUserId, Presence) == EOnlineCachedResult::Success)
		{
			bIsLeader = PartyInfo.IsLeader(LocalUserId);
			bIsFriend = McpSubsystem->GetMcpFriendsService()->IsFriend(LocalUserId, *PartyInfo.LeaderId);

			uint32 PresencePermissions = static_cast<uint32>(PartyInfo.Config->PresencePermissions);

#define HAS_PUBLISH_ID_PERMISSION(PermissionMask) (((PermissionMask << 4) & PresencePermissions) != 0)
#define HAS_PUBLISH_KEY_PERMISSION(PermissionMask) (((PermissionMask) & PresencePermissions) != 0)

			// Determine if we have permission to publish certain fields to presence
			bool bCanPublishIds = HAS_PUBLISH_ID_PERMISSION(AnyonePermissionMask) || (bIsFriend && HAS_PUBLISH_ID_PERMISSION(FriendPermissionMask)) || (bIsLeader && HAS_PUBLISH_ID_PERMISSION(LeaderPermissionMask));
			bool bCanPublishKey = HAS_PUBLISH_KEY_PERMISSION(AnyonePermissionMask) || (bIsFriend && HAS_PUBLISH_KEY_PERMISSION(FriendPermissionMask)) || (bIsLeader && HAS_PUBLISH_KEY_PERMISSION(LeaderPermissionMask));

#undef HAS_PUBLISH_ID_PERMISSION
#undef HAS_PUBLISH_KEY_PERMISSION

			TSharedPtr<FOnlinePartyMemberMcp> LocalUser = PartyInfo.GetMember(LocalUserId, false);
			TSharedPtr<FOnlinePartyMemberMcp> LeaderUser = PartyInfo.GetLeader(true);

			if (ensure(LocalUser.IsValid()) && ensure(LeaderUser.IsValid()))
			{
				const FString LeaderIdString = bCanPublishIds ? LeaderUser->GetUserId()->ToString() : InvalidPresenceString;
				const FString LeaderIdDebugString = bCanPublishIds ? LeaderUser->GetUserId()->ToDebugString() : InvalidPresenceString;
				const FString LeaderDisplayNameString = bCanPublishIds ? LeaderUser->GetDisplayName() : InvalidPresenceString;
				const FString AccessKeyString = bCanPublishKey ? PartyInfo.GetAccessKey() : InvalidPresenceString;

				UE_LOG_ONLINEPARTY(Display, TEXT("Publishing party to presence DisplayName(%s) PartyId(%s) LeaderId(%s) LeaderDisplayName(%s) AccessKey(%s) HasPassword(%d) IsAcceptingMembers(%d) NotAcceptingReason(%d)"),
				                   *LocalUser->GetDisplayName(), *PartyInfo.PartyId->ToString(), *LeaderIdDebugString, *LeaderDisplayNameString, *AccessKeyString, !PartyInfo.Config->Password.IsEmpty(), PartyInfo.Config->bIsAcceptingMembers, PartyInfo.Config->NotAcceptingMembersReason);

				FOnlinePartyJoinInfoData JoinInfoData = FOnlinePartyJoinInfoData(*LocalUser->GetUserId(),
				                                                                 LocalUser->GetDisplayName(),
				                                                                 *PartyInfo.PartyId,
				                                                                 PartyInfo.PartyTypeId,
				                                                                 *LeaderUser->GetUserId(),
				                                                                 LeaderUser->GetDisplayName(),
				                                                                 PartyInfo.GetAccessKey(),
				                                                                 McpSubsystem->GetAppId(),
				                                                                 FString::Printf(TEXT("%d"), GetBuildUniqueId()),
				                                                                 !PartyInfo.Config->Password.IsEmpty(),
				                                                                 PartyInfo.Config->bIsAcceptingMembers,
				                                                                 PartyInfo.GetMemberCount(true) == 1,
				                                                                 PartyInfo.Config->NotAcceptingMembersReason);
				FString JoinInfoDataJson = JoinInfoData.ToJson(false);

				Presence->Status.Properties.FindOrAdd(FString::Printf(TEXT("%s.%d"), *JoinInfoDataAttributeId, PartyInfo.PartyTypeId.GetValue())) = JoinInfoDataJson;
				McpSubsystem->GetPresenceInterface()->SetPresence(LocalUserId, Presence->Status);
				bSuccess = true;
			}
			else
			{
				UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::PublishPartyInfoToPresence local user or leader was invalid. LocalUser.IsValid=%d LeaderUser.IsValid=%d user %s party %s"), LocalUser.IsValid(), LeaderUser.IsValid(), *LocalUserId.ToDebugString(), *PartyInfo.PartyId->ToString());
			}
		}
	}

	if (bSuccess)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::PublishPartyInfoToPresence success to publish presence user %s party %s"), *LocalUserId.ToDebugString(), *PartyInfo.PartyId->ToString());
	}
	else
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::PublishPartyInfoToPresence failure to publish presence user %s party %s"), *LocalUserId.ToDebugString(), *PartyInfo.PartyId->ToString());
	}
}

void FOnlinePartySystemMcp::CheckPendingCmdLineInvite()
{
	FString TokenString;
	if (FParse::Value(FCommandLine::Get(), TEXT("party_joininfo_token="), TokenString))
	{
		CommandLineInvite = InternalMakeJoinInfoFromToken(TokenString);
	}
}

TSharedPtr<const FOnlinePartyId> FOnlinePartySystemMcp::GetInvitePartyIdByFriendId(const FUniqueNetId& LocalUserId, const FUniqueNetId& FriendId)
{
	const TSharedPtr<FOnlinePartyJoinInfoMcp> Invite = PendingInvites.FindOrAdd(LocalUserId.ToString()).FindBySourceId(FriendId);
	if (Invite.IsValid())
	{
		return Invite->GetPartyId();
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindParty(const FString& PartyIdString) const
{
	const TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(PartyIdString);
	if (PartyInfo)
	{
		return *PartyInfo;
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindParty(const FOnlinePartyId& PartyId) const
{
	return FindParty(PartyId.ToString());
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindPartyAndTestLeadership(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const
{
	return FindPartyAndTestLeadership(LocalUserId, PartyId.ToString());
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindPartyAndTestLeadership(const FUniqueNetId& LocalUserId, const FString& PartyIdString) const
{
	const TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(PartyIdString);
	if (PartyInfo)
	{
		if ((*PartyInfo)->IsLeader(LocalUserId))
		{
			return *PartyInfo;
		}
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindPartyAndTestMembership(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId) const
{
	return FindPartyAndTestMembership(LocalUserId, PartyId.ToString());
}

TSharedPtr<FOnlinePartyMcp> FOnlinePartySystemMcp::FindPartyAndTestMembership(const FUniqueNetId& LocalUserId, const FString& PartyIdString) const
{
	const TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(PartyIdString);
	if (PartyInfo)
	{
		if ((*PartyInfo)->IsMember(LocalUserId, false))
		{
			return *PartyInfo;
		}
	}
	return nullptr;
}

bool FOnlinePartySystemMcp::GetPartyInfoAndMember(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing)
{
	return GetPartyInfoAndMember(LocalUserId, PartyId.ToString(), OutPartyInfo, OutMember, bIncludeSanitizing);
}

bool FOnlinePartySystemMcp::GetPartyInfoAndMember(const FString& LocalUserIdString, const FString& PartyIdString, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing)
{
	const TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(PartyIdString);
	if (PartyInfo)
	{
		const TSharedPtr<FOnlinePartyMemberMcp> FoundMember = (*PartyInfo)->GetMember(LocalUserIdString, bIncludeSanitizing);
		if (FoundMember.IsValid())
		{
			OutPartyInfo = *PartyInfo;
			OutMember = FoundMember;
			return true;
		}
	}
	return false;
}

bool FOnlinePartySystemMcp::GetPartyInfoAndMember(const FUniqueNetId& LocalUserId, const FString& PartyIdString, TSharedPtr<FOnlinePartyMcp>& OutPartyInfo, TSharedPtr<FOnlinePartyMemberMcp>& OutMember, bool bIncludeSanitizing)
{
	return GetPartyInfoAndMember(LocalUserId.ToString(), PartyIdString, OutPartyInfo, OutMember, bIncludeSanitizing);
}

void FOnlinePartySystemMcp::FInviteArray::Add(const TSharedRef<FOnlinePartyJoinInfoMcp>& JoinInfo)
{
	Invites.Add(JoinInfo);
}

TSharedPtr<FOnlinePartyJoinInfoMcp> FOnlinePartySystemMcp::FInviteArray::FindBySourceId(const FUniqueNetId& SourceId) const
{
	for (const TSharedRef<FOnlinePartyJoinInfoMcp>& Invite : Invites)
	{
		if (*Invite->GetSourceUserId() == SourceId)
		{
			return Invite;
		}
	}
	return nullptr;
}

TSharedPtr<FOnlinePartyJoinInfoMcp> FOnlinePartySystemMcp::FInviteArray::FindBySourceIdAndPartyId(const FUniqueNetId& SourceId, const FString& PartyIdString) const
{
	for (const TSharedRef<FOnlinePartyJoinInfoMcp>& Invite : Invites)
	{
		if (*Invite->GetSourceUserId() == SourceId && *Invite->GetPartyId()->ToString() == PartyIdString)
		{
			return Invite;
		}
	}
	return nullptr;
}

int FOnlinePartySystemMcp::FInviteArray::Remove(const TSharedRef<FOnlinePartyJoinInfoMcp>& JoinInfo)
{
	return Invites.Remove(JoinInfo);
}

int FOnlinePartySystemMcp::FInviteArray::RemoveBySourceId(const FUniqueNetId& SourceId)
{
	return Invites.RemoveAll([&SourceId](const TSharedRef<FOnlinePartyJoinInfoMcp>& Invite)
	{
		return *Invite->GetSourceUserId() == SourceId;
	});
}

int FOnlinePartySystemMcp::FInviteArray::RemoveByPartyId(const FOnlinePartyId& PartyId)
{
	return Invites.RemoveAll([&PartyId](const TSharedRef<FOnlinePartyJoinInfoMcp>& Invite)
	{
		return *Invite->GetPartyId() == PartyId;
	});
}

TSharedRef<FOnlinePartyJoinInfoMcp> FOnlinePartySystemMcp::InternalMakeJoinInfoFromToken(const FString& Token)
{
	TSharedRef<FOnlinePartyJoinInfoMcp> JoinInfo = MakeShared<FOnlinePartyJoinInfoMcp>();
	JoinInfo->FromToken(Token);
	return JoinInfo;
}

void FOnlinePartySystemMcp::ConvertMemberJidToUserId(FString& UserIdString, const FXmppUserJid& MemberJid) const
{
	FString DisplayName;
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(DisplayName, UserIdString, Resource, MemberJid);
}

void FOnlinePartySystemMcp::ConvertMemberJidToUserId(FString& DisplayName, FString& UserIdString, const FXmppUserJid& MemberJid) const
{
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(DisplayName, UserIdString, Resource, MemberJid);
}

bool FOnlinePartySystemMcp::HandleXmppMessage(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const FPartyMessageBase& Message)
{
	if (Message.Type() == FPartyJoinRequestMessageMcp::TypeString)
	{
		OnPartyJoinRequestMessageReceived(LocalUserId, SenderUserId, SenderUserJid, static_cast<const FPartyJoinRequestMessageMcp&>(Message), false);
	}
	else if (Message.Type() == FPartyJoinRequestApprovedMessageMcp::TypeString)
	{
		OnPartyJoinRequestApprovedMessageReceived(LocalUserId, SenderUserId, SenderUserJid, static_cast<const FPartyJoinRequestApprovedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyJoinRequestRejectedMessageMcp::TypeString)
	{
		OnPartyJoinRequestRejectedMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyJoinRequestRejectedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyJoinAcknowledgedMessageMcp::TypeString)
	{
		OnPartyJoinAcknowledgedMessageReceived(LocalUserId, SenderUserId, SenderUserJid, static_cast<const FPartyJoinAcknowledgedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyJoinAcknowledgedResponseMessageMcp::TypeString)
	{
		OnPartyJoinAcknowledgedResponseMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyJoinAcknowledgedResponseMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyInvitationMessageMcp::TypeString)
	{
		OnPartyInvitationMessageReceived(LocalUserId, SenderUserId, SenderUserJid, static_cast<const FPartyInvitationMessageMcp&>(Message), false);
	}
	else if (Message.Type() == FPartyInvitationResponseMessageMcp::TypeString)
	{
		OnPartyInvitationResponseMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyInvitationResponseMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyLeaveRequestMessageMcp::TypeString)
	{
		OnPartyLeaveRequestMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyLeaveRequestMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyLeaveRequestResponseMessageMcp::TypeString)
	{
		OnPartyLeaveRequestResponseMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyLeaveRequestResponseMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberPromoteRequestMessageMcp::TypeString)
	{
		OnPartyMemberPromoteRequestMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberPromoteRequestMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberPromoteRequestResponseMessageMcp::TypeString)
	{
		OnPartyMemberPromoteRequestResponseMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberPromoteRequestResponseMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberKickRequestMessageMcp::TypeString)
	{
		OnPartyMemberKickRequestMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberKickRequestMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberKickRequestResponseMessageMcp::TypeString)
	{
		OnPartyMemberKickRequestResponseMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberKickRequestResponseMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberJoinedMessageMcp::TypeString)
	{
		OnPartyMemberJoinedMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberJoinedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberExitedMessageMcp::TypeString)
	{
		OnPartyMemberExitedMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberExitedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberPromotedMessageMcp::TypeString)
	{
		OnPartyMemberPromotedMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberPromotedMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyUpdatePartyConfigurationMessageMcp::TypeString)
	{
		OnPartyUpdatePartyConfigurationMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyUpdatePartyConfigurationMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyDataMessageMcp::TypeString)
	{
		OnPartyDataMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyDataMessageMcp&>(Message));
	}
	else if (Message.Type() == FPartyMemberDataMessageMcp::TypeString)
	{
		OnPartyMemberDataMessageReceived(LocalUserId, SenderUserId, static_cast<const FPartyMemberDataMessageMcp&>(Message));
	}
	else
	{
		return false;
	}
	return true;
}

void FOnlinePartySystemMcp::HandleSanitizedInvitation(bool bSuccess, const FString& SanitizedDisplayName, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<const FUniqueNetId> SenderUserId, FXmppUserJid SenderUserJid, struct FPartyInvitationMessageMcp Message)
{
	if (bSuccess) Message.DisplayName = SanitizedDisplayName;
	OnPartyInvitationMessageReceived(*LocalUserId, *SenderUserId, SenderUserJid, Message, true);
}

void FOnlinePartySystemMcp::HandleSanitizedJoinRequest(bool bSuccess, const FString& SanitizedDisplayName, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<const FUniqueNetId> SenderUserId, FXmppUserJid SenderUserJid, struct FPartyJoinRequestMessageMcp Message)
{
	if (bSuccess) Message.DisplayName = SanitizedDisplayName;
	OnPartyJoinRequestMessageReceived(*LocalUserId, *SenderUserId, SenderUserJid, Message, true);
}

void FOnlinePartySystemMcp::HandleSanitizedPartyMemberArray(bool bSuccess, const TArray<FString>& SanitizedDisplayNames, TSharedRef<const FUniqueNetId> LocalUserId, TSharedRef<FOnlinePartyMcp> PartyInfo, TArray<TSharedRef<FOnlinePartyMemberMcp>> Members)
{
	const TSharedPtr<FOnlinePartyMcp> ExistingParty = FindPartyAndTestLeadership(*LocalUserId, PartyInfo->PartyId->ToString());
	if (ExistingParty == PartyInfo)
	{
		for (int32 Index = 0; Index < Members.Num(); ++Index)
		{
			if (bSuccess)
			{
				Members[Index]->SanitizedDisplayName = SanitizedDisplayNames[Index];
				Members[Index]->SetSanitizingDisplayName(false);
			}
			else
			{
				UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::HandleSanitizedPartyMemberArray failed to sanitize name '%s'."), *Members[Index]->GetDisplayName());
				Members[Index]->SanitizedDisplayName = TEXT("");
			}

			if (!bSuppressJoinDelegates)
			{
				TriggerOnPartyMemberJoinedDelegates(*LocalUserId, *PartyInfo->PartyId, *Members[Index]->GetUserId());
				TriggerOnPartyMemberDataReceivedDelegates(*LocalUserId, *PartyInfo->PartyId, *Members[Index]->GetUserId(), Members[Index]->MemberData);

				if (PartyInfo->LeaderId.IsValid() && PartyInfo->LeaderId == Members[Index]->GetUserId())
				{
					TriggerOnPartyMemberChangedDelegates(*LocalUserId, *PartyInfo->PartyId, *Members[Index]->GetUserId(), EMemberChangedReason::Promoted);
				}
			}
		}

		PublishPartyInfoToPresence(*LocalUserId, *PartyInfo);
	}
	else
	{
		UE_LOG_ONLINEPARTY(Display, TEXT("FOnlinePartySystemMcp::HandleSanitizedPartyMemberArray completed for party we are no longer in '%s'."), *PartyInfo->PartyId->ToString());
	}
}

void AssignConfigMessageToPartyInfo(FOnlinePartyMcp& PartyInfo, const FPartyConfigMessageBase& ConfigMessage)
{
	PartyInfo.Config->PresencePermissions = ConfigMessage.PresencePermissions.EnumValue;
	PartyInfo.Config->InvitePermissions = ConfigMessage.InvitePermissions.EnumValue;
	PartyInfo.Config->bShouldRemoveOnDisconnection = ConfigMessage.PartyFlags.ShouldRemoveOnDisconnection;
	PartyInfo.Config->bIsAcceptingMembers = ConfigMessage.PartyFlags.IsAcceptingMembers;
	PartyInfo.Config->NotAcceptingMembersReason = ConfigMessage.NotAcceptingMembersReason;
	PartyInfo.Config->bChatEnabled = ConfigMessage.PartyFlags.HasChatEnabled;
	PartyInfo.Config->MaxMembers = ConfigMessage.MaxMembers;
	PartyInfo.Config->Password = ConfigMessage.Password;
	PartyInfo.Config->ClientConfigData.FromJson(ConfigMessage.ClientData);
	PartyInfo.AccessKey = ConfigMessage.AccessKey;
	PartyInfo.bHasMucRoom = ConfigMessage.PartyFlags.HasMucRoom;
}

void FOnlinePartySystemMcp::OnPartyJoinRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinRequestMessageMcp& Message, bool bSanitized)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestMessageReceived - entered - user(%s) sender(%s) sanitized(%d)"), *LocalUserId.ToDebugString(), *SenderUserId.ToDebugString(), bSanitized);

	ensure(Message.IsValid());

	const bool bIsSameApp = Message.AppId == McpSubsystem->GetAppId();
	const bool bIsSameBuild = Message.BuildId == FString::Printf(TEXT("%d"), GetBuildUniqueId());

	TSharedPtr<FOnlinePartyMcp> Party;
	TSharedPtr<FOnlinePartyMemberMcp> LocalMember;
	GetPartyInfoAndMember(LocalUserId, Message.PartyId, Party, LocalMember, false);

	bool bPartyActive = Party.IsValid() && Party->State == EPartyState::Active;
	bool bShouldCreateInvite = false;
	bool bIsSenderDisconnected = false;
	bool bIsLocalLeader = false;
	TSharedPtr<FOnlinePartyMemberMcp> SenderMember;
	FString ErrorStr;

	if (Party.IsValid() && LocalMember.IsValid())
	{
		bIsLocalLeader = Party->IsLeader(LocalUserId);
		bShouldCreateInvite = Party->PendingJoinRequests.Find(SenderUserId.ToString()) == nullptr;
		SenderMember = Party->GetMember(SenderUserId, true);
		bIsSenderDisconnected = SenderMember.IsValid() && SenderMember->MemberState == EMemberState::Disconnected;
	}

	if (bIsSameApp && bIsSameBuild && Party.IsValid() && LocalMember.IsValid() && bPartyActive && bIsLocalLeader && bShouldCreateInvite && (!SenderMember.IsValid() || bIsSenderDisconnected))
	{
		if (!SenderMember.IsValid())
		{
			if (Message.AccessKey == Party->Config->Password || Message.AccessKey == Party->AccessKey)
			{
				if (!bSanitized)
				{
					if (Party->Config->JoinRequestAction != EJoinRequestAction::AutoReject)
					{
						int LocalUserNum = 0;
						IMessageSanitizerPtr MessageSanitizer;
						FString SanitizerExcludePlatform;
						if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(LocalUserId, LocalUserNum))
						{
							MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
						}
						if (MessageSanitizer.IsValid() && SanitizerExcludePlatform != Message.Platform)
						{
							MessageSanitizer->SanitizeMessage(Message.DisplayName, FOnMessageProcessed::CreateThreadSafeSP(this, &FOnlinePartySystemMcp::HandleSanitizedJoinRequest, LocalUserId.AsShared(), SenderUserId.AsShared(), SenderUserJid, Message));
							return;
						}
					}
				}

				Party->PendingJoinRequests.Add(SenderUserId.ToString(), MakeShared<FOnlinePartyPendingJoinRequestInfoMcp>(SenderUserId, Message.DisplayName, Message.Platform, SenderUserJid.Resource));
				if (Party->Config->JoinRequestAction == EJoinRequestAction::AutoApprove)
				{
					ApproveJoinRequest(LocalUserId, *Party->PartyId, SenderUserId, true, 0);
				}
				else if (Party->Config->JoinRequestAction == EJoinRequestAction::AutoReject)
				{
					ApproveJoinRequest(LocalUserId, *Party->PartyId, SenderUserId, false, 0);
				}
				else if (OnPartyJoinRequestReceivedDelegates.IsBound())
				{
					TriggerOnPartyJoinRequestReceivedDelegates(LocalUserId, *Party->PartyId, SenderUserId);
				}
				else
				{
					ErrorStr = TEXT("No approval mechanism registered");
				}
				if (Party->RemovePendingInvite(SenderUserId))
				{
					TriggerOnPartyInvitesChangedDelegates(LocalUserId);
				}
				UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestMessageReceived success. user=%s"), *LocalUserId.ToDebugString());
				return;
			}
		}
		else
		{
			ensure(bIsSenderDisconnected);
		}
	}

	EJoinRequestRejectionType RejectionType;
	FString RejectionParam;
	if (Party.IsValid())
	{
		if (bIsSameApp)
		{
			if (bIsSameBuild)
			{
				if (LocalMember.IsValid())
				{
					if (bPartyActive)
					{
						if (bIsLocalLeader)
						{
							if (bShouldCreateInvite)
							{
								if (SenderMember.IsValid())
								{
									RejectionType = EJoinRequestRejectionType::AlreadyMember;;
								}
								else
								{
									RejectionType = EJoinRequestRejectionType::BadKey;
								}
							}
							else
							{
								RejectionType = EJoinRequestRejectionType::AlreadyPending;
							}
						}
						else
						{
							RejectionType = EJoinRequestRejectionType::NotLeader;
							TSharedPtr<FOnlinePartyMemberMcp> LeaderUser = Party->GetLeader(true);
							if (LeaderUser.IsValid())
							{
								RejectionParam = LeaderUser->GetUserId()->ToString();
							}
						}
					}
					else
					{
						RejectionType = EJoinRequestRejectionType::NotMember;
					}
				}
				else
				{
					RejectionType = EJoinRequestRejectionType::NotMember;
				}
			}
			else
			{
				RejectionType = EJoinRequestRejectionType::BadBuild;
			}
		}
		else
		{
			RejectionType = EJoinRequestRejectionType::BadAppId;
		}
	}
	else
	{
		RejectionType = EJoinRequestRejectionType::NotMember;
	}

	FPartyJoinRequestRejectedMessageMcp RejectionMessage(Message.PartyId);
	RejectionMessage.RejectionType.EnumValue = RejectionType;
	RejectionMessage.RejectionParam = RejectionParam;
	bool bSuccess = false;
	if (SendXmppMessage(LocalUserId, SenderUserId, RejectionMessage, SenderUserJid.Resource))
	{
		bSuccess = true;
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("could not send JoinRequestRejected response to user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}

	if (bSuccess)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestMessageReceived success. user=%s"), *LocalUserId.ToDebugString());
	}
	else
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestMessageReceived failed to respond. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	}
}

void FOnlinePartySystemMcp::OnPartyJoinRequestApprovedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinRequestApprovedMessageMcp& Message)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestApprovedMessageReceived - entered - user=%s"), *LocalUserId.ToDebugString());

	FString ErrorStr;
	TSharedRef<FOnlinePartyMcp>* PartyInfoPtr = PartyIdToPartyMap.Find(Message.PartyId);
	if (PartyInfoPtr)
	{
		TSharedRef<FOnlinePartyMcp> PartyInfo = *PartyInfoPtr;

		FPendingJoinOp* PendingOp = PendingJoinOps.Find(Message.PartyId);
		if (PendingOp)
		{
			if (PartyInfo->State == EPartyState::JoinPending)
			{
				if (PartyInfo->LeaderId.IsValid())
				{
					if (Message.MemberUserIdArray.Num() == Message.MemberDisplayNameArray.Num() &&
						Message.MemberUserIdArray.Num() == Message.MemberPlatformArray.Num() &&
						Message.MemberUserIdArray.Num() == Message.MemberXmppResourceArray.Num())
					{
						FPartyJoinAcknowledgedMessageMcp JoinAcknowledgedMessage(PartyInfo->PartyId->ToString());

						if (SendXmppMessage(LocalUserId, SenderUserId, JoinAcknowledgedMessage, SenderUserJid.Resource))
						{
							AssignConfigMessageToPartyInfo(PartyInfoPtr->Get(), Message);
							PartyInfo->bIsConnected = true;
							ensure(Message.MemberUserIdArray.Num() == Message.MemberDisplayNameArray.Num());
							ensure(Message.MemberPlatformArray.Num() == Message.MemberDisplayNameArray.Num());

							ConvertPartyIdStringToRoomId(PartyInfo->PartyId->ToString(), PartyInfo->RoomId);

							TSharedRef<FOnlinePartyMemberMcp> MyMember = MakeShared<FOnlinePartyMemberMcp>(
								LocalUserId.ToString(),
								GetLocalUserDisplayName(McpSubsystem, LocalUserId),
								GetLocalUserDisplayName(McpSubsystem, LocalUserId),
								GetPlatformAuthType(),
								GetLocalUserXmppResource(McpSubsystem, LocalUserId),
								EMemberState::Active
							);

							PartyInfo->Members.Add(LocalUserId.ToString(), MyMember);
							PartyInfo->State = EPartyState::Active;

							int LocalUserNum = 0;
							IMessageSanitizerPtr MessageSanitizer;
							FString SanitizerExcludePlatform;
							if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(LocalUserId, LocalUserNum))
							{
								MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
							}

							TArray<FString> SanitizingMemberNames;
							TArray<TSharedRef<FOnlinePartyMemberMcp>> SanitizingMembers;

							if (MessageSanitizer.IsValid())
							{
								SanitizingMemberNames.Reserve(Message.MemberUserIdArray.Num());
								SanitizingMembers.Reserve(Message.MemberUserIdArray.Num());
							}

							if (Message.MemberUserIdArray.Num() > 0)
							{
								for (int MemberIndex = 0; MemberIndex < Message.MemberUserIdArray.Num(); ++MemberIndex)
								{
									FString NewMemberUserId = Message.MemberUserIdArray[MemberIndex];
									FString NewMemberDisplayName = Message.MemberDisplayNameArray[MemberIndex];
									FString NewMemberPlatform = Message.MemberPlatformArray[MemberIndex];
									FString NewMemberXmppResource = Message.MemberXmppResourceArray[MemberIndex];

									TSharedRef<FOnlinePartyMemberMcp> NewMember = MakeShared<FOnlinePartyMemberMcp>(
										NewMemberUserId,
										NewMemberDisplayName,
										FString(),
										NewMemberPlatform,
										NewMemberXmppResource,
										EMemberState::Active
									);
									if (Message.MemberPlatformArray[MemberIndex] == SanitizerExcludePlatform)
									{
										NewMember->SanitizedDisplayName = NewMemberDisplayName;
									}
									else
									{
										SanitizingMemberNames.Add(NewMemberDisplayName);
										SanitizingMembers.Add(NewMember);
										NewMember->SetSanitizingDisplayName(true);
									}

									(*PartyInfoPtr)->Members.Add(NewMemberUserId, NewMember);
								}
							}

							if (SanitizingMemberNames.Num() > 0)
							{
								bSuppressJoinDelegates = true;
								MessageSanitizer->SanitizeMessageArray(SanitizingMemberNames, FOnMessageArrayProcessed::CreateThreadSafeSP(this, &FOnlinePartySystemMcp::HandleSanitizedPartyMemberArray, LocalUserId.AsShared(), *PartyInfoPtr, SanitizingMembers));
								bSuppressJoinDelegates = false;
							}

							PendingOp->CompletionDelegate.ExecuteIfBound(LocalUserId, (*PartyInfoPtr)->PartyId.Get(), EJoinPartyCompletionResult::Succeeded, 0);
							TriggerOnPartyJoinedDelegates(LocalUserId, (*PartyInfoPtr)->PartyId.Get());

							for (auto MemberIterator = (*PartyInfoPtr)->Members.CreateIterator(); MemberIterator; ++MemberIterator)
							{
								if (MemberIterator.Value()->GetUserId().Get() != LocalUserId && !MemberIterator.Value()->bIsSanitizingDisplayName)
								{
									TriggerOnPartyMemberJoinedDelegates(LocalUserId, (*PartyInfoPtr)->PartyId.Get(), *MemberIterator.Value()->GetUserId());
								}
							}


							TSharedPtr<FOnlinePartyMemberMcp> Leader = (*PartyInfoPtr)->GetLeader(false);
							if (Leader.IsValid())
							{
								TriggerOnPartyMemberChangedDelegates(LocalUserId, (*PartyInfoPtr)->PartyId.Get(), *Leader->GetUserId(), EMemberChangedReason::Promoted);
							}

							PublishPartyInfoToPresence(LocalUserId, PartyInfoPtr->Get());

							PendingJoinOps.Remove(Message.PartyId);
							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestApprovedMessageReceived successful. user=%s"), *LocalUserId.ToDebugString());
							return;
						}
						else
						{
							ErrorStr = FString::Printf(TEXT("failed to send FPartyJoinAcknowledgedMessageMcp message to leader(%s)"), *SenderUserId.ToDebugString());
						}
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("received invalid parameters from leader (%s): UserIds %d, Names %d, Platforms %d, XmppResources %d"),
						                           *SenderUserId.ToDebugString(),
						                           Message.MemberUserIdArray.Num(),
						                           Message.MemberDisplayNameArray.Num(),
						                           Message.MemberPlatformArray.Num(),
						                           Message.MemberXmppResourceArray.Num());
					}
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("unexpected user for message from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("received join responce to party that is not in the pending state from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
			}

			PendingJoinOps.Remove(Message.PartyId);
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("received message without pending join request from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
			PartyIdToPartyMap.Remove(Message.PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("received join responce to party i have no knowledge of from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestApprovedMessageReceived unhandled. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyJoinRequestRejectedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyJoinRequestRejectedMessageMcp& Message)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestRejectedMessageReceived - entered - user=%s"), *LocalUserId.ToDebugString());

	FString ErrorStr;

	const TSharedRef<FOnlinePartyMcp>* PartyInfo = PartyIdToPartyMap.Find(Message.PartyId);
	if (PartyInfo)
	{
		if ((*PartyInfo)->State == EPartyState::JoinPending)
		{
			FPendingJoinOp* PendingOp = PendingJoinOps.Find(Message.PartyId);

			FString RejectionString;
			EJoinPartyCompletionResult Result = EJoinPartyCompletionResult::UnknownInternalFailure;
			int RejectedReason = 0;
			if (PendingOp)
			{
				switch (Message.RejectionType.EnumValue)
				{
				case EJoinRequestRejectionType::Rejected:
					RejectionString = TEXT("Refused by leader");
					Result = EJoinPartyCompletionResult::NotApproved;
					RejectedReason = FCString::Atoi(*Message.RejectionParam);
					break;
				case EJoinRequestRejectionType::BadKey:
					RejectionString = TEXT("bad reservation key");
					Result = EJoinPartyCompletionResult::JoinInfoInvalid;
					break;
				case EJoinRequestRejectionType::NoSpace:
					RejectionString = TEXT("no space in party");
					Result = EJoinPartyCompletionResult::NoSpace;
					break;
				case EJoinRequestRejectionType::NotLeader:
					RejectionString = TEXT("recipient not leader of party");
					Result = EJoinPartyCompletionResult::RequesteeNotLeader;

					if (!Message.RejectionParam.IsEmpty() && Message.RejectionParam != LocalUserId.ToString() && Message.RejectionParam != SenderUserId.ToString())
					{
						const int MAX_REDIRECT_ATTEMPTS = 1;
						if (PendingOp->NumRedirectsAttempted < MAX_REDIRECT_ATTEMPTS)
						{
							FPartyJoinRequestMessageMcp JoinRequestMessage(Message.PartyId);
							JoinRequestMessage.AppId = McpSubsystem->GetAppId();
							JoinRequestMessage.BuildId = FString::Printf(TEXT("%d"), GetBuildUniqueId());
							JoinRequestMessage.AccessKey = PendingOp->AccessKey;
							JoinRequestMessage.DisplayName = GetLocalUserDisplayName(McpSubsystem, LocalUserId);
							JoinRequestMessage.Platform = GetPlatformAuthType();

							TSharedRef<const FUniqueNetIdString> NewLeaderId = MakeShared<const FUniqueNetIdString>(Message.RejectionParam);

							if (SendXmppMessage(LocalUserId, *NewLeaderId, JoinRequestMessage, FString()))
							{
								++PendingOp->NumRedirectsAttempted;
								UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestRejectedMessageReceived NotLeader, re-attempting join to new leader %s, number of redirects attempts %d/%d. user=%s"), *Message.RejectionParam, PendingOp->NumRedirectsAttempted, MAX_REDIRECT_ATTEMPTS, *LocalUserId.ToDebugString());
							}
						}
					}
					break;
				case EJoinRequestRejectionType::NotMember:
					RejectionString = TEXT("recipient not a member of party");
					Result = EJoinPartyCompletionResult::RequesteeNotMember;
					break;
				case EJoinRequestRejectionType::AlreadyPending:
					RejectionString = TEXT("already joining party");
					Result = EJoinPartyCompletionResult::AlreadyJoiningParty;
					break;
				case EJoinRequestRejectionType::AlreadyMember:
					RejectionString = TEXT("already in party");
					Result = EJoinPartyCompletionResult::AlreadyInParty;
					break;
				case EJoinRequestRejectionType::BadBuild:
					RejectionString = TEXT("build id doesn't match");
					Result = EJoinPartyCompletionResult::NotApproved;
					break;
				case EJoinRequestRejectionType::BadAppId:
					RejectionString = TEXT("app id doesn't match");
					Result = EJoinPartyCompletionResult::NotApproved;
					break;
				}

				PendingOp->CompletionDelegate.ExecuteIfBound(LocalUserId, (*PartyInfo)->PartyId.Get(), Result, RejectedReason);
				PendingJoinOps.Remove(Message.PartyId);
				PartyIdToPartyMap.Remove(Message.PartyId);

				UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestRejectedMessageReceived successful. user=%s reason=%s"), *LocalUserId.ToDebugString(), *RejectionString);
				return;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("received message without pending join request from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("received join responce to party that is not in the pending state from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("received join responce to party i have no knowledge of from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyJoinRequestRejectedMessageReceived unhandled. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyJoinAcknowledgedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyJoinAcknowledgedMessageMcp& Message)
{
	FString ErrorStr;

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestLeadership(LocalUserId, Message.PartyId);
	if (PartyInfo.IsValid())
	{
		const TSharedPtr<FOnlinePartyMemberMcp> PendingMember = PartyInfo->GetMember(SenderUserId, true);

		if (PendingMember.IsValid())
		{
			if (PendingMember->MemberState == EMemberState::Pending)
			{
				FPartyMemberJoinedMessageMcp MemberJoinedMessage(PartyInfo->PartyId->ToString());
				MemberJoinedMessage.NewMemberId = PendingMember->GetUserId()->ToString();
				MemberJoinedMessage.NewMemberDisplayName = PendingMember->GetDisplayName();
				MemberJoinedMessage.NewMemberPlatform = PendingMember->GetPlatform();
				MemberJoinedMessage.NewMemberXmppResource = PendingMember->XmppResource;

				FPartyJoinAcknowledgedResponseMessageMcp ResponseMessage(PartyInfo->PartyId->ToString());

				if (SendXmppMessageToParty(LocalUserId, *PartyInfo, MemberJoinedMessage, false, SenderUserId) && SendXmppMessage(LocalUserId, SenderUserId, ResponseMessage, SenderUserJid.Resource))
				{
					PendingMember->MemberPreviousState = PendingMember->MemberState;
					PendingMember->MemberState = EMemberState::Active;
					PendingMember->ElapsedTimeSinceLastStateChange = 0.0;

					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinAcknowledgedMessageReceived successful. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
					return;
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("failed to send messages in response to user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("received join responce to party that user is a member of."));
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("received message without pending join request from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("received join responce to party i have no knowledge of from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyJoinAcknowledgedMessageReceived unhandled. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyJoinAcknowledgedResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyJoinAcknowledgedResponseMessageMcp& Message)
{
	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> Member;
	GetPartyInfoAndMember(LocalUserId, Message.PartyId, PartyInfo, Member, true);

	FString ErrorStr;
	if (!PartyInfo.IsValid())
	{
		ErrorStr = FString::Printf(TEXT("received join responce to party that is not in the pending state from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (PartyInfo->State == EPartyState::Active)
	{
		const TSharedPtr<FOnlinePartyMemberMcp> MyMember = PartyInfo->GetMember(LocalUserId, false);
		ensure(MyMember.IsValid());

		FPartyMemberDataMessageMcp DataMessage(PartyInfo->PartyId->ToString());
		Member->MemberData->ToJsonFull(DataMessage.Payload);
		Member->MemberData->OnPacketSent(DataMessage.Payload.Len(), PartyInfo->GetMemberCount(true), false);

		if (SendXmppMessageToParty(LocalUserId, *PartyInfo, DataMessage, true, FUniqueNetIdString()))
		{
			UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyJoinAcknowledgedResponseMessageReceived successful. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
			return;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("received join responce to party that is not in the pending state from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
		}
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyJoinAcknowledgedResponseMessageReceived unhandled. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyInvitationMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const FXmppUserJid& SenderUserJid, const struct FPartyInvitationMessageMcp& Message, bool bSanitized)
{
	const TSharedPtr<FOnlinePartyMcp> Party = FindPartyAndTestMembership(LocalUserId, Message.PartyId);

	const bool bHasParty = Party.IsValid();
	const bool bIsSameApp = Message.AppId == McpSubsystem->GetAppId();
	const bool bIsSameBuild = Message.BuildId == FString::Printf(TEXT("%d"), GetBuildUniqueId());
	const bool bIsBlocked = McpSubsystem->GetMcpFriendsService()->IsPlayerBlocked(LocalUserId, SenderUserId);

	if (!bHasParty && bIsSameApp && bIsSameBuild && !bIsBlocked)
	{
		if (!bSanitized)
		{
			int LocalUserNum = 0;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(LocalUserId, LocalUserNum))
			{
				FString SanitizerExcludePlatform;
				const IMessageSanitizerPtr MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
				if (MessageSanitizer.IsValid() && SanitizerExcludePlatform != Message.Platform)
				{
					MessageSanitizer->SanitizeMessage(Message.DisplayName, FOnMessageProcessed::CreateThreadSafeSP(this, &FOnlinePartySystemMcp::HandleSanitizedInvitation, LocalUserId.AsShared(), SenderUserId.AsShared(), SenderUserJid, Message));
					return;
				}
			}
		}

		FInviteArray& UserInvites = PendingInvites.FindOrAdd(LocalUserId.ToString());
		const TSharedRef<FOnlinePartyJoinInfoMcp> NewJoinInfo = MakeShared<FOnlinePartyJoinInfoMcp>(SenderUserId, SenderUserJid.Resource, Message);
		TSharedPtr<FOnlinePartyJoinInfoMcp> FoundInvite = UserInvites.FindBySourceIdAndPartyId(SenderUserId, Message.PartyId);
		UserInvites.Add(NewJoinInfo);

		if (!FoundInvite.IsValid())
		{
			TriggerOnPartyInviteReceivedDelegates(LocalUserId, FOnlinePartyIdMcp(Message.PartyId), SenderUserId);
		}

		TriggerOnPartyInvitesChangedDelegates(LocalUserId);

		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyInvitationMessageReceived success. user=%s party=%s"), *LocalUserId.ToDebugString(), *Message.PartyId);
	}
	else
	{
		// Reject the invite if we already have the party or if the build is different
		if (bHasParty || (bIsSameApp && !bIsSameBuild))
		{
			// Only send the message if we are not blocked or if the party type is different from our primary party type
			if (!bIsBlocked || Party->PartyTypeId != GetPrimaryPartyTypeId())
			{
				FPartyInvitationResponseMessageMcp RejectionResponse(Message.PartyId);
				RejectionResponse.Response.EnumValue = EInvitationResponse::BadBuild;
				SendXmppMessage(LocalUserId, SenderUserId, RejectionResponse, SenderUserJid.Resource);
			}
		}

		const FString ErrorStr = FString::Printf(TEXT("received invite from %s to party %s (%d): %s, %s (local %s - remote %s), %s, %s"),
		                                         *SenderUserId.ToDebugString(),
		                                         *Message.PartyId,
		                                         Message.PartyTypeId,
		                                         bIsBlocked ? TEXT("blocked") : TEXT("not blocked"),
		                                         bIsSameApp ? TEXT("same app") : TEXT("different app"),
		                                         *McpSubsystem->GetAppId(),
		                                         *Message.AppId,
		                                         bIsSameBuild ? TEXT("same build") : TEXT("different build"),
		                                         bHasParty ? TEXT("in party already") : TEXT("not in party already"));

		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyInvitationMessageReceived unhandled. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
	}
}

void FOnlinePartySystemMcp::OnPartyInvitationResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyInvitationResponseMessageMcp& Message)
{
	FString ErrorStr;
	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindParty(Message.PartyId);

	if (!PartyInfo.IsValid())
	{
		ErrorStr = FString::Printf(TEXT("message for unknown party from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (!PartyInfo->GetMember(LocalUserId, false).IsValid())
	{
		ErrorStr = FString::Printf(TEXT("message for known party that I am somehow not a member of from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (PartyInfo->GetMember(SenderUserId, false).IsValid())
	{
		ErrorStr = FString::Printf(TEXT("message from current member user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (!PartyInfo->HasPendingInvite(SenderUserId))
	{
		ErrorStr = FString::Printf(TEXT("message with no record of an invite issued from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else
	{
		PartyInfo->RemovePendingInvite(SenderUserId);
		TriggerOnPartyInviteResponseReceivedDelegates(LocalUserId, *PartyInfo->PartyId, SenderUserId, Message.Response.EnumValue);
		TriggerOnPartyInvitesChangedDelegates(LocalUserId);
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyInvitationResponseMessageReceived success. user=%s"), *LocalUserId.ToDebugString());
		return;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyInvitationResponseMessageReceived failure. user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyLeaveRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyLeaveRequestMessageMcp& Message)
{
	FPartyLeaveRequestResponseMessageMcp ResponseMessage(Message.PartyId);

	if (SenderUserId == LocalUserId)
	{
		const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);
		if (PartyInfo.IsValid())
		{
			const TSharedPtr<FOnlinePartyMemberMcp> Member = PartyInfo->GetMember(LocalUserId, false);


			if (Member.IsValid() && /*Member->MemberState == EMemberState::Disconnecting*/PartyInfo->State == EPartyState::LeavePending)
			{
				FPartyMemberExitedMessageMcp NotificationMessage(PartyInfo->PartyId->ToString());
				NotificationMessage.MemberId = Member->GetUserId()->ToString();
				NotificationMessage.Reason.EnumValue = EMemberExitedReason::Left;

				ResponseMessage.bSuccess = SendXmppMessageToParty(LocalUserId, *PartyInfo, NotificationMessage, true, FUniqueNetIdString());
			}
		}
	}

	OnPartyLeaveRequestResponseMessageReceived(LocalUserId, SenderUserId, ResponseMessage);
}

void FOnlinePartySystemMcp::OnPartyLeaveRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyLeaveRequestResponseMessageMcp& Message)
{
	UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::OnPartyLeaveRequestResponseMessageReceived - entered - userId=%s senderId=%s partyId=%s"), *LocalUserId.ToDebugString(), *SenderUserId.ToDebugString(), *Message.PartyId);

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);

	FString ErrorStr;
	if (!PartyInfo.IsValid())
	{
		ErrorStr = FString::Printf(TEXT("message for unknown party from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (!PendingLeaveOps.Contains(Message.PartyId))
	{
		ErrorStr = FString::Printf(TEXT("message for known party that I have no pending op for from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else if (SenderUserId != LocalUserId)
	{
		ErrorStr = FString::Printf(TEXT("message from someone than self from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}
	else
	{
		const FPendingPartyOp<FOnLeavePartyComplete> PendingOp = PendingLeaveOps.FindAndRemoveChecked(Message.PartyId);
		PartyInfo->State = EPartyState::CleanUp;
		PendingOp.CompletionDelegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, ELeavePartyCompletionResult::Succeeded);
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyLeaveRequestResponseMessageReceived success userId=%s senderId=%s partyId=%s"), *LocalUserId.ToDebugString(), *SenderUserId.ToDebugString(), *Message.PartyId);
		return;
	}
	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyLeaveRequestResponseMessageReceived failure userId=%s senderId=%s partyId=%s error=%s"), *LocalUserId.ToDebugString(), *SenderUserId.ToDebugString(), *Message.PartyId, *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyMemberPromoteRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromoteRequestMessageMcp& Message)
{
	TSharedPtr<FOnlinePartyMcp> Party;
	TSharedPtr<FOnlinePartyMemberMcp> LocalMember;
	FPendingPromotionOp* PendingOp = nullptr;


	if (GetPartyInfoAndMember(LocalUserId, Message.PartyId, Party, LocalMember, false))
	{
		if (Party->LeaderId.IsValid() && *Party->LeaderId == LocalUserId)
		{
			PendingOp = PendingPromoteOps.Find(Message.PartyId);
		}
	}

	const TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PendingOp ? Party->GetMember(Message.ActionTargetUserId, true) : nullptr;

	FPartyMemberPromoteRequestResponseMessageMcp ResponseMessage(Message.PartyId);
	ResponseMessage.ActionTargetUserId = Message.ActionTargetUserId;
	ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::UnknownServiceFailure;

	if (!Party.IsValid())
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::UnknownParty;
	}
	else if (!LocalMember.IsValid())
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::NotMember;
	}
	else if (!Party->LeaderId.IsValid() || *Party->LeaderId != LocalUserId)
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::NotLeader;
	}
	else if (SenderUserId != LocalUserId)
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::UnknownServiceFailure;
	}
	else if (!PendingOp)
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::UnknownServiceFailure;
	}
	else if (!TargetMember.IsValid())
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::TargetNotMember;
	}
	else if (*TargetMember->GetUserId() != *PendingOp->NewLeaderId)
	{
		ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::UnknownServiceFailure;
	}
	else
	{
		FPartyMemberPromotedMessageMcp NotificationMessage(Party->PartyId->ToString());
		NotificationMessage.PromotedMemberUserId = Message.ActionTargetUserId;

		if (SendXmppMessageToParty(LocalUserId, *Party, NotificationMessage, true, FUniqueNetIdString()))
		{
			ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::Success;
		}
	}

	OnPartyMemberPromoteRequestResponseMessageReceived(LocalUserId, SenderUserId, ResponseMessage);
}

void FOnlinePartySystemMcp::OnPartyMemberPromoteRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromoteRequestResponseMessageMcp& Message)
{
	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> LocalMember;
	GetPartyInfoAndMember(LocalUserId, Message.PartyId, PartyInfo, LocalMember, false);

	FString ErrorStr;
	EPromoteMemberCompletionResult Result = EPromoteMemberCompletionResult::UnknownInternalFailure;

	if (PartyInfo.IsValid())
	{
		if (LocalMember.IsValid())
		{
			if (PartyInfo->IsLeader(LocalUserId))
			{
				if (SenderUserId == LocalUserId)
				{
					const FPendingPromotionOp* PendingOp = PendingPromoteOps.Find(PartyInfo->PartyId->ToString());
					if (PendingOp != nullptr)
					{
						const TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PartyInfo->GetMember(Message.ActionTargetUserId, true);
						if (TargetMember.IsValid())
						{
							if (*TargetMember->GetUserId() == *PendingOp->NewLeaderId)
							{
								if (Message.MemberActionRequestResult.EnumValue == EMemberActionRequestResult::Success)
								{
									const FPendingPromotionOp PendingOpCopy = *PendingOp;
									PendingPromoteOps.Remove(PartyInfo->PartyId->ToString());

									PartyInfo->LeaderId = TargetMember->UserId;

									PendingOpCopy.CompletionDelegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, *PartyInfo->LeaderId, EPromoteMemberCompletionResult::Succeeded);
									TriggerOnPartyMemberChangedDelegates(LocalUserId, *PartyInfo->PartyId, *PartyInfo->LeaderId, EMemberChangedReason::Promoted);
									PublishPartyInfoToPresence(LocalUserId, *PartyInfo);

									UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberPromoteRequestResponseMessageReceived success userId(%s)"), *LocalUserId.ToDebugString());
									return;
								}
								else
								{
									switch (Message.MemberActionRequestResult.EnumValue)
									{
									case EMemberActionRequestResult::UnknownServiceFailure:
										Result = EPromoteMemberCompletionResult::UnknownInternalFailure;
										break;
									case EMemberActionRequestResult::UnknownParty:
										Result = EPromoteMemberCompletionResult::UnknownParty;
										break;
									case EMemberActionRequestResult::NotMember:
										Result = EPromoteMemberCompletionResult::LocalMemberNotMember;
										break;
									case EMemberActionRequestResult::NotLeader:
										Result = EPromoteMemberCompletionResult::LocalMemberNotLeader;
										break;
									case EMemberActionRequestResult::TargetNotMember:
										Result = EPromoteMemberCompletionResult::TargetNotMember;
										break;
									case EMemberActionRequestResult::Success:
										checkNoEntry(); // Success handled in the if block above
										break;
									}
									ErrorStr = FString::Printf(TEXT("!bResultIsSuccessful"));
								}
							}
							else
							{
								ErrorStr = FString::Printf(TEXT("!bAreMessageAndPendingTargetTheSame"));
								Result = EPromoteMemberCompletionResult::UnknownInternalFailure;
							}
						}
						else
						{
							ErrorStr = FString::Printf(TEXT("!bIsTargetMember"));
							Result = EPromoteMemberCompletionResult::TargetNotMember;
						}

						// Remove pending and trigger the delegate with the failure result
						{
							const FPendingPromotionOp PendingOpCopy = *PendingOp;
							PendingPromoteOps.Remove(PartyInfo->PartyId->ToString());
							PendingOpCopy.CompletionDelegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, *PartyInfo->LeaderId, Result);
						}
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("!bHasPendingOp"));
						// Result = EPromoteMemberCompletionResult::UnknownInternalFailure;		
					}
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("!bAmITheSender"));
					// Result = EPromoteMemberCompletionResult::UnknownInternalFailure;		
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("!bIsLocalUserLeader"));
				// Result = EPromoteMemberCompletionResult::LocalMemberNotLeader;
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("!bIsLocalUserMember"));
			// Result = EPromoteMemberCompletionResult::LocalMemberNotMember;
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("!bIsPartyValid"));
		// Result = EPromoteMemberCompletionResult::UnknownParty;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberPromoteRequestResponseMessageReceived failure userId(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyMemberKickRequestMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberKickRequestMessageMcp& Message)
{
	FString ErrorStr;

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestLeadership(LocalUserId, Message.PartyId);
	const TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PartyInfo.IsValid() ? PartyInfo->GetMember(Message.ActionTargetUserId, true) : nullptr;

	FPartyMemberKickRequestResponseMessageMcp ResponseMessage(Message.PartyId);
	ResponseMessage.ActionTargetUserId = Message.ActionTargetUserId;

	if (PartyInfo.IsValid() && SenderUserId == LocalUserId && TargetMember.IsValid() && TargetMember->MemberState == EMemberState::Kicking)
	{
		FPartyMemberExitedMessageMcp NotificationMessage(PartyInfo->PartyId->ToString());
		NotificationMessage.MemberId = Message.ActionTargetUserId;

		if (SendXmppMessageToParty(LocalUserId, *PartyInfo, NotificationMessage, true, FUniqueNetIdString()))
		{
			ResponseMessage.MemberActionRequestResult.EnumValue = EMemberActionRequestResult::Success;
		}
	}

	OnPartyMemberKickRequestResponseMessageReceived(LocalUserId, SenderUserId, ResponseMessage);
}

void FOnlinePartySystemMcp::OnPartyMemberKickRequestResponseMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberKickRequestResponseMessageMcp& Message)
{
	FString ErrorStr;
	EKickMemberCompletionResult Result = EKickMemberCompletionResult::UnknownClientFailure;

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);
	if (PartyInfo.IsValid())
	{
		const TSharedPtr<FOnlinePartyMemberMcp> TargetMember = PartyInfo->GetMember(Message.ActionTargetUserId, true);
		if (TargetMember.IsValid())
		{
			ensure(TargetMember->UserId->ToString() == Message.ActionTargetUserId);

			TMap<FString, FPendingPartyOp<FOnKickPartyMemberComplete>>* MemberToPendingKickOpMapPtr = PendingKickOps.Find(Message.PartyId);
			ensure(MemberToPendingKickOpMapPtr);

			const FPendingPartyOp<FOnKickPartyMemberComplete>* PendingKickOp = MemberToPendingKickOpMapPtr->Find(Message.ActionTargetUserId);
			if (PendingKickOp)
			{
				if (TargetMember->MemberState == EMemberState::Kicking)
				{
					const FPendingPartyOp<FOnKickPartyMemberComplete> PendingOp = *PendingKickOp;
					MemberToPendingKickOpMapPtr->Remove(Message.ActionTargetUserId);

					TargetMember->ElapsedTimeSinceLastStateChange = 0.0;
					TargetMember->MemberPreviousState = TargetMember->MemberState;
					TargetMember->MemberState = EMemberState::Kicked;

					PendingOp.CompletionDelegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, *TargetMember->GetUserId(), Message.MemberActionRequestResult.EnumValue == EMemberActionRequestResult::Success ? EKickMemberCompletionResult::Succeeded : EKickMemberCompletionResult::UnknownClientFailure);

					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberKickRequestResponseMessageReceived success.user = %s"), *LocalUserId.ToDebugString());
					return;
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("!bIsTargetBeingKicked"));
				}

				PendingKickOp->CompletionDelegate.ExecuteIfBound(LocalUserId, *PartyInfo->PartyId, *TargetMember->GetUserId(), Result);
				MemberToPendingKickOpMapPtr->Remove(Message.ActionTargetUserId);
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("!bHasPendingOp"));
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("!bIsTargetMember"));
			Result = EKickMemberCompletionResult::RemoteMemberNotMember;
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("!bIsValidPartyInfo"));
		Result = EKickMemberCompletionResult::UnknownParty;
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberKickRequestResponseMessageReceived unhandled.user = %s error = %s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyMemberJoinedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberJoinedMessageMcp& Message)
{
	FString SenderUserIdDebugString = SenderUserId.ToDebugString();
	FString ErrorStr;

	TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);
	if (PartyInfo.IsValid())
	{
		TSharedPtr<FOnlinePartyMemberMcp> MyMember = PartyInfo->GetMember(LocalUserId, false);

		if (MyMember.IsValid())
		{
			if (PartyInfo->GetLeader().IsValid() && PartyInfo->GetLeader()->GetUserId().Get() == LocalUserId)
			{
				int ActiveMembers = PartyInfo->ActiveMemberCount(true);

				if (PartyInfo->IsMember(Message.NewMemberId, true))
				{
					TSharedPtr<FOnlinePartyMemberMcp> NewMember = PartyInfo->GetMember(Message.NewMemberId, true);

					if (NewMember.IsValid() && NewMember->MemberState == EMemberState::Active)
					{
						FPartyDataMessageMcp DataMessage(PartyInfo->PartyId->ToString());
						PartyInfo->PartyData->ToJsonFull(DataMessage.Payload);
						PartyInfo->PartyData->OnPacketSent(DataMessage.Payload.Len(), 1, false);

						bool bPartyDataUpdated = SendXmppMessage(LocalUserId, *NewMember->GetUserId(), DataMessage, NewMember->GetXmppResource());

						MyMember = PartyInfo->GetMember(LocalUserId, false);
						ensure(MyMember.IsValid());

						FPartyMemberDataMessageMcp MemberDataMessage(PartyInfo->PartyId->ToString());
						MyMember->MemberData->ToJsonFull(MemberDataMessage.Payload);
						MyMember->MemberData->OnPacketSent(MemberDataMessage.Payload.Len(), 1, false);

						bool bMemberDataUpdated = SendXmppMessage(LocalUserId, *NewMember->GetUserId(), MemberDataMessage, NewMember->GetXmppResource());

						if (bPartyDataUpdated && bMemberDataUpdated)
						{
							if (ActiveMembers == 1)
							{
								PublishPartyInfoToPresence(LocalUserId, *PartyInfo);
							}

							TriggerOnPartyMemberJoinedDelegates(LocalUserId, *PartyInfo->PartyId, *NewMember->GetUserId());

							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberJoinedMessageReceived success.user = %s"), *LocalUserId.ToDebugString());
							return;
						}
						else
						{
							ErrorStr = FString::Printf(TEXT("message from non meber user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
						}
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("message from non meber user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
					}
				}
				else
				{
					FString SanitizerExcludePlatform;
					int LocalUserNum = 0;
					IMessageSanitizerPtr MessageSanitizer;
					if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(LocalUserId, LocalUserNum))
					{
						MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
					}

					TSharedRef<FOnlinePartyMemberMcp> NewMember = MakeShared<FOnlinePartyMemberMcp>(
						Message.NewMemberId,
						Message.NewMemberDisplayName,
						FString(),
						Message.NewMemberPlatform,
						Message.NewMemberXmppResource,
						EMemberState::Active
					);
					PartyInfo->Members.Add(Message.NewMemberId, NewMember);

					if (Message.NewMemberPlatform == SanitizerExcludePlatform)
					{
						NewMember->SanitizedDisplayName = Message.NewMemberDisplayName;
					}
					else if (MessageSanitizer.IsValid())
					{
						TArray<FString> SanitizingMemberNames;
						SanitizingMemberNames.Add(Message.NewMemberDisplayName);

						TArray<TSharedRef<FOnlinePartyMemberMcp>> SanitizingMembers;
						SanitizingMembers.Add(NewMember);

						NewMember->SetSanitizingDisplayName(true);

						bSuppressJoinDelegates = true;
						MessageSanitizer->SanitizeMessageArray(SanitizingMemberNames, FOnMessageArrayProcessed::CreateThreadSafeSP(this, &FOnlinePartySystemMcp::HandleSanitizedPartyMemberArray, LocalUserId.AsShared(), PartyInfo.ToSharedRef(), SanitizingMembers));
						bSuppressJoinDelegates = false;
					}

					MyMember = PartyInfo->GetMember(LocalUserId, false);
					ensure(MyMember.IsValid());

					FPartyMemberDataMessageMcp MemberDataMessage(PartyInfo->PartyId->ToString());
					MyMember->MemberData->ToJsonFull(MemberDataMessage.Payload);
					MyMember->MemberData->OnPacketSent(MemberDataMessage.Payload.Len(), 1, false);

					if (SendXmppMessage(LocalUserId, NewMember->GetUserId().Get(), MemberDataMessage, NewMember->GetXmppResource()))
					{
						if (!NewMember->bIsSanitizingDisplayName)
						{
							TriggerOnPartyMemberJoinedDelegates(LocalUserId, *PartyInfo->PartyId, *NewMember->GetUserId());

							UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberJoinedMessageReceived success.user = %s"), *LocalUserId.ToDebugString());
							return;
						}
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("message from non meber user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
					}
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("message from non meber user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
			}
		}
		else
		{
			if (PartyInfo->GetLeader().IsValid() && PartyInfo->GetLeader()->GetUserId().Get() == SenderUserId)
			{
				ErrorStr = FString::Printf(TEXT("message for known party that I am somehow not a member of from user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("message from non member user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
			}
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("message from non member user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberJoinedMessageReceived unhandled.user = %s error = %s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyMemberExitedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberExitedMessageMcp& Message)
{
	FString SenderUserIdDebugString = SenderUserId.ToDebugString();
	FString ErrorStr;

	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);
	const bool bIsValidPartyInfo = PartyInfo.IsValid();

	bool bIsSenderValid = false;
	if (bIsValidPartyInfo)
	{
		if (Message.Reason.EnumValue == EMemberExitedReason::Left)
		{
			bIsSenderValid = SenderUserId.ToString() == Message.MemberId;
		}
		else
		{
			bIsSenderValid = PartyInfo->IsLeader(SenderUserId);
		}
	}

	TSharedPtr<FOnlinePartyMemberMcp> MessageMember = nullptr;

	if (bIsValidPartyInfo)
	{
		MessageMember = PartyInfo->GetMember(Message.MemberId, true);
	}

	const bool bIsMessageUserMember = MessageMember.IsValid();
	if (bIsValidPartyInfo)
	{
		if (bIsSenderValid)
		{
			if (bIsMessageUserMember)
			{
				if (LocalUserId == *MessageMember->GetUserId())
				{
					PartyInfo->State = EPartyState::CleanUp;
					TriggerOnPartyMemberExitedDelegates(LocalUserId, *PartyInfo->PartyId, LocalUserId, EMemberExitedReason::Kicked);
				}
				else
				{
					switch (Message.Reason.EnumValue)
					{
					case EMemberExitedReason::Left:
						MessageMember->MemberPreviousState = MessageMember->MemberState;
						MessageMember->MemberState = EMemberState::Left;
						MessageMember->ElapsedTimeSinceLastStateChange = 0.0;
						break;
					case EMemberExitedReason::Removed:
						MessageMember->MemberPreviousState = MessageMember->MemberState;
						MessageMember->MemberState = EMemberState::Removed;
						MessageMember->ElapsedTimeSinceLastStateChange = 0.0;
						break;
					case EMemberExitedReason::Kicked:
						MessageMember->MemberPreviousState = MessageMember->MemberState;
						MessageMember->MemberState = EMemberState::Kicked;
						MessageMember->ElapsedTimeSinceLastStateChange = 0.0;
						break;
					}
				}

				UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberExitedMessageReceived success user=%s"), *LocalUserId.ToDebugString());
				return;
			}
			else
			{
				ErrorStr = TEXT("!bIsMessageUserMember");
			}
		}
		else
		{
			ErrorStr = TEXT("!bIsSenderValid");
		}
	}
	else
	{
		ErrorStr = TEXT("!bIsValidPartyInfo");
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberExitedMessageReceived failure user=%s error=%s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyMemberPromotedMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberPromotedMessageMcp& Message)
{
	FString SenderUserIdDebugString = SenderUserId.ToDebugString();
	FString ErrorStr;

	TSharedPtr<FOnlinePartyMcp> PartyInfo = FindPartyAndTestMembership(LocalUserId, Message.PartyId);
	TSharedPtr<FOnlinePartyMemberMcp> TargetMember = nullptr;
	if (PartyInfo.IsValid())
	{
		TargetMember = PartyInfo->GetMember(Message.PromotedMemberUserId);

		if (PartyInfo->IsLeader(SenderUserId))
		{
			PartyInfo->LeaderId = TargetMember->GetUserId();

			if (!TargetMember->bIsSanitizingDisplayName)
			{
				TriggerOnPartyMemberChangedDelegates(LocalUserId, *PartyInfo->PartyId, *TargetMember->GetUserId(), EMemberChangedReason::Promoted);
			}

			PublishPartyInfoToPresence(LocalUserId, *PartyInfo);
			UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberPromotedMessageReceived success userId(%s)"), *LocalUserId.ToDebugString());
			return;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("message from non leader member user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("message from non member user %s for party %s"), *SenderUserIdDebugString, *Message.PartyId);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberPromotedMessageReceived unhandled. user(%s) error(%s)"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyUpdatePartyConfigurationMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyUpdatePartyConfigurationMessageMcp& Message)
{
	const TSharedRef<FOnlinePartyMcp>* PartyInfoPtr = PartyIdToPartyMap.Find(Message.PartyId);
	FString ErrorStr;
	if (PartyInfoPtr)
	{
		const TSharedRef<FOnlinePartyMcp>& PartyInfo = *PartyInfoPtr;
		if (PartyInfo->IsMember(LocalUserId))
		{
			if (PartyInfo->IsMember(SenderUserId))
			{
				if (PartyInfo->GetLeader().IsValid())
				{
					if (SenderUserId == *PartyInfo->GetLeader()->GetUserId())
					{
						AssignConfigMessageToPartyInfo(*PartyInfo, Message);
						TriggerOnPartyConfigChangedDelegates(LocalUserId, *PartyInfo->PartyId, PartyInfo->Config);
						PublishPartyInfoToPresence(LocalUserId, *PartyInfo);
						UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyUpdateInfoMessageReceived success userId=%s senderId=%s partyId=%s"), *LocalUserId.ToDebugString(), *SenderUserId.ToDebugString(), *Message.PartyId);
						return;
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("update message from non-leader from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
					}
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("update message while LeaderId is nullptr from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
				}
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("message from non member user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("message for known party that I am somehow not a member of from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("message for unknown party from user %s for party %s"), *SenderUserId.ToDebugString(), *Message.PartyId);
	}


	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyUpdateInfoMessageReceived unhandled.user = %s error = %s"), *LocalUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnPartyDataMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyDataMessageMcp& Message)
{
	const TSharedPtr<FOnlinePartyMcp> PartyInfo = FindParty(Message.PartyId);
	if (PartyInfo.IsValid())
	{
		PartyInfo->PartyData->FromJson(Message.Payload);
		TriggerOnPartyDataReceivedDelegates(LocalUserId, *PartyInfo->PartyId, PartyInfo->PartyData);
	}
	else
	{
		UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartyMcp party data received for non existant party %s"), *Message.PartyId);
	}
}

void FOnlinePartySystemMcp::OnPartyMemberDataMessageReceived(const FUniqueNetId& LocalUserId, const FUniqueNetId& SenderUserId, const struct FPartyMemberDataMessageMcp& Message)
{
	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> SenderMember;
	GetPartyInfoAndMember(SenderUserId, Message.PartyId, PartyInfo, SenderMember, true);

	FString ErrorStr;
	if (!PartyInfo.IsValid())
	{
		ErrorStr = TEXT("Unknown party");
	}
	else if (!SenderMember.IsValid())
	{
		ErrorStr = TEXT("Sender is not a member");
	}
	else if (SenderUserId == LocalUserId)
	{
		ErrorStr = TEXT("Sender is self");;
	}
	else
	{
		SenderMember->MemberData->FromJson(Message.Payload);
		SenderMember->bHasReceivedPartyMemberData = true;
		if (!SenderMember->GetSanitizingDisplayName())
		{
			TriggerOnPartyMemberDataReceivedDelegates(LocalUserId, *PartyInfo->PartyId, *SenderMember->GetUserId(), SenderMember->MemberData);
		}
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnPartyMemberDataMessageReceived - Success. user=%s party=%s sender=%s"), *LocalUserId.ToDebugString(), *Message.PartyId, *SenderUserId.ToDebugString());
		return;
	}
	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnPartyMemberDataMessageReceived - Failure. user=%s, party=%s sender=%s error = %s"), *LocalUserId.ToDebugString(), *Message.PartyId, *SenderUserId.ToDebugString(), *ErrorStr);
}

void FOnlinePartySystemMcp::OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppMessage>& XmppMessage)
{
	if (!XmppMessage->Type.StartsWith(TEXT("com.epicgames.party"))) return;

	TSharedPtr<const FUniqueNetId> LocalUserId = MakeShared<FUniqueNetIdString>(Connection->GetUserJid().Id);
	TSharedPtr<const FUniqueNetId> SenderUserId = MakeShared<FUniqueNetIdString>(UserJid.Id);

	FString AppId;
	FString Platform;
	XmppMessage->FromJid.ParseResource(AppId, Platform);

	bool bLogPayloadSeparately = false;
	const bool bSameClient = !AppId.IsEmpty() && AppId == McpSubsystem->GetAppId();

	TSharedPtr<FPartyMessageBase> NewMessage = nullptr;
	if (bSameClient)
	{
		if (XmppMessage->Type == FPartyJoinRequestMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyJoinRequestMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyJoinRequestApprovedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyJoinRequestApprovedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyJoinRequestRejectedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyJoinRequestRejectedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyJoinAcknowledgedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyJoinAcknowledgedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyJoinAcknowledgedResponseMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyJoinAcknowledgedResponseMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyLeaveRequestMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyLeaveRequestMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyLeaveRequestResponseMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyLeaveRequestResponseMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberPromoteRequestMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberPromoteRequestMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberPromoteRequestResponseMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberPromoteRequestResponseMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberKickRequestMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberKickRequestMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberKickRequestResponseMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberKickRequestResponseMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberJoinedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberJoinedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberExitedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberExitedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyMemberPromotedMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberPromotedMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyUpdatePartyConfigurationMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyUpdatePartyConfigurationMessageMcp>(FString());
		}
		else if (XmppMessage->Type == FPartyDataMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyDataMessageMcp>(FString());
			bLogPayloadSeparately = true;
		}
		else if (XmppMessage->Type == FPartyMemberDataMessageMcp::TypeString)
		{
			NewMessage = MakeShared<FPartyMemberDataMessageMcp>(FString());
			bLogPayloadSeparately = true;
		}
		else if (XmppMessage->Type == PartyLeaveRequestResponseMessageMcp::TypeString)
		{
			NewMessage = MakeShared<PartyLeaveRequestResponseMessageMcp>(FString());
		}
	}

	// Party invites are allowed to be received globally across apps
	if (XmppMessage->Type == FPartyInvitationMessageMcp::TypeString)
	{
		NewMessage = MakeShared<FPartyInvitationMessageMcp>(FString());
	}
	else if (XmppMessage->Type == FPartyInvitationResponseMessageMcp::TypeString)
	{
		NewMessage = MakeShared<FPartyInvitationResponseMessageMcp>(FString());
	}

	FString ErrorStr;

	if (NewMessage.IsValid())
	{
		NewMessage->FromJson(XmppMessage->Payload);
		if (NewMessage->IsValid())
		{
			if (HandleXmppMessage(*LocalUserId, *SenderUserId, UserJid, *NewMessage))
			{
				if (bLogPayloadSeparately)
				{
					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::XmppMessage OnReceived success type=%s user=%s from=%s"), *XmppMessage->Type, *LocalUserId->ToDebugString(), *SenderUserId->ToDebugString());
					UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("FOnlinePartySystemMcp::XmppMessage OnReceived success payload=%s"), *XmppMessage->Payload);
				}
				else
				{
					UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::XmppMessage OnReceived success type=%s user=%s from=%s payload=%s"), *XmppMessage->Type, *LocalUserId->ToDebugString(), *SenderUserId->ToDebugString(), *XmppMessage->Payload);
				}
				return;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("failed HandleXmppMessage for message of type %s from %s for party %s"), *XmppMessage->Type, *UserJid.Id, *NewMessage->PartyId);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("malformed message of type %s from %s for party %s"), *XmppMessage->Type, *UserJid.Id, *NewMessage->PartyId);
		}
	}
	else
	{
		ErrorStr = FString::Printf(TEXT("unknown message of type %s from %s"), *XmppMessage->Type, *UserJid.Id);
	}

	UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::XmppMessage OnReceived failure sameclient=%s error=%s type=%s user=%s from=%s payload=%s"),
	                   bSameClient ? TEXT("true") : TEXT("false"),
	                   *ErrorStr,
	                   *XmppMessage->Type,
	                   *LocalUserId->ToDebugString(),
	                   *SenderUserId->ToDebugString(),
	                   *XmppMessage->Payload);
}

void FOnlinePartySystemMcp::OnXmppJoinRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FString& RoomId, const FString& Error)
{
	FString ErrorStr;
	FString PartyIdString;
	ConvertRoomIdToPartyIdString(RoomId, PartyIdString);
	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> PartyMember;
	if (GetPartyInfoAndMember(Connection->GetUserJid().Id, PartyIdString, PartyInfo, PartyMember, false))
	{
		if (PartyInfo->MucRoomConnectionState == EMucRoomConnectionState::Connecting)
		{
			PartyInfo->RoomId = RoomId;
			PartyInfo->MucRoomConnectionState = EMucRoomConnectionState::Connected;
			if (PartyInfo->LeaderId.IsValid() && *PartyInfo->LeaderId == *PartyMember->GetUserId())
			{
				PartyInfo->bHasMucRoom = true;
				if (!InternalUpdateParty(*PartyMember->GetUserId(), *PartyInfo, ErrorStr))
				{
					UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnXmppJoinRoom unhandled message. error: %s"), *ErrorStr);
					return;
				}
			}

			UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnXmppJoinRoom success."));
			return;
		}
		else
		{
			UE_LOG_ONLINEPARTY(Warning, TEXT("FOnlinePartySystemMcp::OnXmppJoinRoom unhandled message. error: %s"), *ErrorStr);
			return;
		}
	}
}

void FOnlinePartySystemMcp::OnXmppRoomMemberExit(const TSharedRef<IXmppConnection>& Connection, const FString& RoomId, const FXmppUserJid& MemberJid)
{
	FString ErrorStr;
	FString LocalUserIdString = Connection->GetUserJid().Id;

	TSharedPtr<FOnlinePartyMcp> PartyInfo;
	TSharedPtr<FOnlinePartyMemberMcp> PartyMember;

	FString OtherUserIdString;
	ConvertMemberJidToUserId(OtherUserIdString, MemberJid);

	FString PartyIdString;
	if (ConvertRoomIdToPartyIdString(RoomId, PartyIdString))
	{
		if (GetPartyInfoAndMember(LocalUserIdString, PartyIdString, PartyInfo, PartyMember, false))
		{
			TSharedPtr<FOnlinePartyMemberMcp> LeavingMember = PartyInfo->GetMember(OtherUserIdString);
			if (LeavingMember.IsValid())
			{
				if (LeavingMember->MemberState == EMemberState::Active)
				{
					LeavingMember->MemberPreviousState = LeavingMember->MemberState;
					LeavingMember->MemberState = EMemberState::Disconnecting;
					LeavingMember->ElapsedTimeSinceLastStateChange = 0.0f;
				}
				UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnXmppRoomMemberExit success userId=%s senderId=%s partyId=%s"), *LocalUserIdString, *OtherUserIdString, *PartyInfo->PartyId->ToDebugString());
				return;
			}
			else
			{
				ErrorStr = TEXT("Leaving member not in party");
			}
		}
		else
		{
			ErrorStr = TEXT("Unknown party");
		}
	}
	else
	{
		ErrorStr = TEXT("Not from party muc room");
		UE_LOG_ONLINEPARTY(VeryVerbose, TEXT("OnlinePartyMcp::OnXmppRoomMemberExit room id %s warning:%s"), *RoomId, *ErrorStr);
		return;
	}

	UE_LOG_ONLINEPARTY(Verbose, TEXT("OnlinePartyMcp::OnXmppRoomMemberExit room id %s error:%s"), *RoomId, *ErrorStr);
}

void FOnlinePartySystemMcp::OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState)
{
	TSharedRef<const FUniqueNetIdString> LocalUserId = MakeShared<const FUniqueNetIdString>(UserJid.Id);

	if (LoginState == EXmppLoginStatus::LoggedIn)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnXmppLoginChanged - logged in user %s"), *LocalUserId->ToDebugString());
		TSharedPtr<IXmppConnection> Connection = McpSubsystem->GetXmppConnection(*LocalUserId);
		FString LocalXmppResource;
		if (Connection.IsValid())
		{
			LocalXmppResource = Connection->GetUserJid().Resource;
		}

		// Set Xmpp resource for all local party members
		for (auto PartyInfoPair = PartyIdToPartyMap.CreateIterator(); PartyInfoPair; ++PartyInfoPair)
		{
			TSharedPtr<FOnlinePartyMemberMcp> LocalMember = PartyInfoPair.Value()->GetMember(*LocalUserId, false);
			if (LocalMember.IsValid())
			{
				LocalMember->SetXmppResource(LocalXmppResource);
			}
		}
	}
	else if (LoginState == EXmppLoginStatus::LoggedOut)
	{
		UE_LOG_ONLINEPARTY(Verbose, TEXT("FOnlinePartySystemMcp::OnXmppLoginChanged - logged out user %s"), *LocalUserId->ToDebugString());

		// Mark disconnected from all parties
		for (auto PartyInfoPair = PartyIdToPartyMap.CreateIterator(); PartyInfoPair; ++PartyInfoPair)
		{
			PartyInfoPair.Value()->bIsConnected = false;
			PartyInfoPair.Value()->State = EPartyState::Disconnected;
			PartyInfoPair.Value()->MucRoomConnectionState = EMucRoomConnectionState::NotConnected;
		}
	}
}
