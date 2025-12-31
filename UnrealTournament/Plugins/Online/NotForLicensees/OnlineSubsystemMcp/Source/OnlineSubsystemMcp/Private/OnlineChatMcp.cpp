#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineChatMcp.h"

#define ONLINECHAT_LOG_PREFIX TEXT("OSS::Chat: ")
#define UE_LOG_ONLINECHAT(Verbosity, Format, ...) \
{ \
UE_LOG(LogOnlineChat, Verbosity, TEXT("%s%s"), ONLINECHAT_LOG_PREFIX, *FString::Printf(Format, ##__VA_ARGS__)); \
}


// ----------------------------------------------------------------------------------------------------
// FChatRoomMemberMcp

int32 FChatRoomMemberMcp::MaxPendingSanitizationMessagesLength = 10;

void FChatRoomMemberMcp::ParseMemberJid(FString& OutNickname, FString& OutUserId, FString& OutResource, const FXmppUserJid& MemberJid)
{
	FString FullUserId;
	if (!MemberJid.Resource.Split(TEXT(":"), &OutNickname, &FullUserId) || !FullUserId.Split(":", &OutUserId, &OutResource))
	{
		OutUserId = MemberJid.GetFullPath();
		OutNickname = MemberJid.Resource;
	}
}

FString FChatRoomMemberMcp::BuildMemberJid(const FString& Nickname, const FString& UserId, const FString& Resource)
{
	return FString::Printf(TEXT("%s:%s:%s"), *Nickname, *UserId, *Resource);
}

FString FChatRoomMemberMcp::ToDebugString() const
{
	return FString::Printf(TEXT("Id: %s Xmpp: %s Nick: %s SanNick: %s Res: %s PendingMsg: %d"),
	                       *UserId->ToString(),
	                       *XmppChatMember.ToDebugString(),
	                       *Nickname,
	                       *SanitizedNickname,
	                       *Resource,
	                       PendingMessages.Num()
	);
}

// ----------------------------------------------------------------------------------------------------
// FChatRoomInfoMcp

FString FChatRoomInfoMcp::ToDebugString() const
{
	ensure(XmppRoomInfo.OwnerId == OwnerId->ToString());

	return FString::Printf(TEXT("Room:[%s] Config: %s Joined: %d"), *XmppRoomInfo.ToDebugString(), *RoomConfig.ToDebugString(), bIsJoined
	);
}

// ----------------------------------------------------------------------------------------------------
// FChatRoomMcp

int32 FChatRoomMcp::MaxMessageHistoryLength = 50;

FChatRoomMcp::FChatRoomMcp()
	: RoomInfo(MakeShared<FChatRoomInfoMcp>()) {}

TSharedRef<FChatRoomMemberMcp> FChatRoomMcp::UpdateXmppMember(const FXmppChatMember& XmppMember, bool& bNeedsSanitization)
{
	const FString MemberId = FChatRoomMemberMcp(XmppMember).GetUserId()->ToString();

	if (Members.Contains(MemberId))
	{
		const TSharedRef<FChatRoomMemberMcp>& Member = Members[MemberId];
		bNeedsSanitization = Member->GetNickname() != XmppMember.Nickname;

		FChatRoomMemberMcp NewMember(XmppMember);
		*Member = MoveTemp(NewMember);

		if (bNeedsSanitization)
		{
			Member->bSanitizingNickname = false;
			Member->SanitizedNickname.Empty();
		}

		return Member;
	}
	else
	{
		bNeedsSanitization = true;
		TSharedRef<FChatRoomMemberMcp> NewMember = MakeShared<FChatRoomMemberMcp>(XmppMember);
		Members.Add(MemberId, NewMember);
		return NewMember;
	}
}

FString FChatRoomMcp::ToDebugString() const
{
	FString MembersStr = TEXT("");
	for (const TPair<FString, TSharedRef<FChatRoomMemberMcp>>& Member : Members)
	{
		if (!MembersStr.IsEmpty()) MembersStr += TEXT(" ");
		MembersStr += Member.Value->ToDebugString();
	}

	return FString::Printf(TEXT("Info: %s NumMessages: %d Members: %s"), *RoomInfo->ToDebugString(), LastMessages.Num(), *MembersStr);
}

// ----------------------------------------------------------------------------------------------------
// FOnlineChatMcp

FOnlineChatMcp::FOnlineChatMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineChatMcp")),
	  bPastInitialLogin(false),
	  bRestrictedGameOnly(false),
	  bOwnerOnRestrictedPlatform(false)
{
	GConfig->GetBool(*IniSectionName, TEXT("bRestrictedGameOnly"), bRestrictedGameOnly, GEngineIni);

	constexpr bool bForceGetSection = false;
	constexpr bool bConstSection = true;
	FConfigSection* ConfigSection = GConfig->GetSectionPrivate(*IniSectionName, bForceGetSection, bConstSection, GEngineIni);
	if (ConfigSection != nullptr)
	{
		for (FConfigSectionMap::TIterator It(*ConfigSection); It; ++It)
		{
			if (It.Key() == TEXT("RestrictedPlatforms"))
			{
				RestrictedPlatforms.AddUnique(It.Value().GetValue());
			}
		}
	}
	bOwnerOnRestrictedPlatform = RestrictedPlatforms.Contains(OwnersPlatform);
}

bool FOnlineChatMcp::CreateRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::CreateRoom - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		// Check if we are not trying to create a password protected room without a password
		if (ChatRoomConfig.bPasswordRequired && ChatRoomConfig.Password.IsEmpty())
		{
			UE_LOG_ONLINECHAT(Error, TEXT("FOnlineChatMcp::CreateRoom - privacy configuration is broken - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
		}

		FXmppRoomConfig XmppRoomConfig;
		XmppRoomConfig.RoomName = RoomId;
		XmppRoomConfig.RoomDesc = TEXT("Default OnlineChatMcp createroom description");
		XmppRoomConfig.bIsPrivate = ChatRoomConfig.bPasswordRequired;
		XmppRoomConfig.Password = ChatRoomConfig.Password;

		const FString NicknameMcp = FChatRoomMemberMcp::BuildMemberJid(Nickname, UserId.ToString(), XmppConnection->GetUserJid().Resource);

		if (XmppConnection->MultiUserChat()->CreateRoom(FXmppRoomId(RoomId), NicknameMcp, XmppRoomConfig))
		{
			RoomJoins.FindOrAdd(UserId.ToString()).FindOrAdd(RoomId) = {RoomId, Nickname, ChatRoomConfig};

			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::CreateRoom - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
			return true;
		}
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::CreateRoom - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	return false;
}

bool FOnlineChatMcp::ConfigureRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FChatRoomConfig& ChatRoomConfig)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::ConfigureRoom - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		FXmppRoomConfig XmppRoomConfig;
		XmppRoomConfig.RoomName = RoomId;
		XmppRoomConfig.RoomDesc = TEXT("Default OnlineChatMcp configureroom description");
		XmppRoomConfig.bIsPrivate = ChatRoomConfig.bPasswordRequired;

		if (ChatRoomConfig.Password.IsEmpty())
		{
			XmppRoomConfig.Password = FGuid::NewGuid().ToString();
		}

		if (XmppConnection->MultiUserChat()->ConfigureRoom(FXmppRoomId(RoomId), XmppRoomConfig))
		{
			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::ConfigureRoom - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
			return true;
		}
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::ConfigureRoom - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	return false;
}

bool FOnlineChatMcp::JoinPublicRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::JoinPublicRoom  - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		const FString NicknameMcp = FChatRoomMemberMcp::BuildMemberJid(Nickname, UserId.ToString(), XmppConnection->GetUserJid().Resource);

		if (XmppConnection->MultiUserChat()->JoinPublicRoom(FXmppRoomId(RoomId), NicknameMcp))
		{
			RoomJoins.FindOrAdd(UserId.ToString()).Add(RoomId, {RoomId, Nickname, ChatRoomConfig});
			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::JoinPublicRoom - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
			return true;
		}
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::JoinPublicRoom - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	return false;
}

bool FOnlineChatMcp::JoinPrivateRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& Nickname, const FChatRoomConfig& ChatRoomConfig)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::JoinPrivateRoom  - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		const FString NicknameMcp = FChatRoomMemberMcp::BuildMemberJid(Nickname, UserId.ToString(), XmppConnection->GetUserJid().Resource);

		if (XmppConnection->MultiUserChat()->JoinPrivateRoom(FXmppRoomId(RoomId), NicknameMcp, ChatRoomConfig.Password))
		{
			RoomJoins.FindOrAdd(UserId.ToString()).Add(RoomId, {RoomId, Nickname, ChatRoomConfig});
			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::JoinPrivateRoom - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
			return true;
		}
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::JoinPrivateRoom - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	return false;
}

bool FOnlineChatMcp::ExitRoom(const FUniqueNetId& UserId, const FChatRoomId& RoomId)
{
	UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::ExitRoom - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		TMap<FString, FOnlineChatMcpJoin>* UserJoins = RoomJoins.Find(UserId.ToString());
		if (UserJoins)
		{
			UserJoins->Remove(RoomId);
		}
		if (XmppConnection->MultiUserChat()->ExitRoom(FXmppRoomId(RoomId)))
		{
			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::ExitRoom - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
			return true;
		}
	}

	UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::ExitRoom - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	return false;
}

bool FOnlineChatMcp::SendRoomChat(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FString& MsgBody)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendRoomChat - entered - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	bool bSuccess = false;
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		bSuccess = XmppConnection->MultiUserChat()->SendChat(FXmppRoomId(RoomId), MsgBody);
		UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendRoomChat - sent - user(%s) room(%s) body(%s)"), *UserId.ToDebugString(), *RoomId, *MsgBody);
	}

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendRoomChat - success - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::SendRoomChat - failure - user(%s) room(%s)"), *UserId.ToDebugString(), *RoomId);
	}
	return bSuccess;
}

bool FOnlineChatMcp::SendPrivateChat(const FUniqueNetId& UserId, const FUniqueNetId& RecipientId, const FString& MsgBody)
{
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendPrivateChat - entered - user(%s) recipient(%s)"), *UserId.ToDebugString(), *RecipientId.ToDebugString());

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	bool bSuccess = false;
	if (XmppConnection.IsValid() && XmppConnection->PrivateChat().IsValid())
	{
		if (IsChatAllowed(UserId, RecipientId))
		{
			FXmppChatMessage XmppChatMsg;
			XmppChatMsg.FromJid = FXmppUserJid(UserId.ToString());

			XmppChatMsg.ToJid = GetChatRecipientJid(RecipientId);
			XmppChatMsg.Body = MsgBody;
			bSuccess = XmppConnection->PrivateChat()->SendChat(RecipientId.ToString(), XmppChatMsg);
			UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendPrivateChat - sent - user(%s) recipient(%s) body(%s)"), *UserId.ToDebugString(), *RecipientId.ToDebugString(), *MsgBody);
		}
		else
		{
			UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::SendPrivateChat - failure - user(%s) recipient(%s). Not allowed to chat with user"), *UserId.ToDebugString(), *RecipientId.ToDebugString());
		}
	}

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::SendPrivateChat - success - user(%s) recipient(%s)"), *UserId.ToDebugString(), *RecipientId.ToDebugString());
	}
	else
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::SendPrivateChat - failure - user(%s) recipient(%s)"), *UserId.ToDebugString(), *RecipientId.ToDebugString());
	}
	return bSuccess;
}

bool FOnlineChatMcp::IsChatAllowed(const FUniqueNetId& UserId, const FUniqueNetId& RecipientId) const
{
	// Block chat if the recipient is blocked
	if (McpSubsystem->GetMcpFriendsService()->IsPlayerBlocked(UserId, RecipientId))
	{
		return false;
	}

	// Chat restricted to same game only
	if (bRestrictedGameOnly)
	{
		const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
		if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
		{
			// Check if the recipient is in the same app through the dynamic roster
			TArray<TSharedPtr<FXmppUserPresence>> RosterPresence = XmppConnection->Presence()->GetRosterPresence(RecipientId.ToString());
			for (const TSharedPtr<FXmppUserPresence>& UserPresence : RosterPresence)
			{
				if (UserPresence->AppId == McpSubsystem->GetAppId())
				{
					return true;
				}
			}
		}
	}

	// Chat restricted by platform
	if (RestrictedPlatforms.Num() > 0)
	{
		const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
		if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
		{
			TArray<TSharedPtr<FXmppUserPresence>> RosterPresence = XmppConnection->Presence()->GetRosterPresence(RecipientId.ToString());
			for (const TSharedPtr<FXmppUserPresence>& UserPresence : RosterPresence)
			{
				// Always allow chat if on the same platform
				if (UserPresence->Platform == OwnersPlatform)
				{
					return true;
				}

				// If we are not on a restricted platform, allow chat to other non-restricted platforms only
				if (!bOwnerOnRestrictedPlatform)
				{
					if (!RestrictedPlatforms.Contains(UserPresence->Platform))
					{
						return true;
					}
				}
			}
		}
		return false;
	}

	return true;
}

void FOnlineChatMcp::GetJoinedRooms(const FUniqueNetId& UserId, TArray<FChatRoomId>& OutRooms)
{
	OutRooms.Empty();

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		if (CachedRooms.Contains(UserId.ToString()))
		{
			CachedRooms[UserId.ToString()].GenerateKeyArray(OutRooms);
		}
	}
}

TSharedPtr<FChatRoomInfo> FOnlineChatMcp::GetRoomInfo(const FUniqueNetId& UserId, const FChatRoomId& RoomId)
{
	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		if (CachedRooms.Contains(UserId.ToString()))
		{
			const auto& UserRooms = CachedRooms[UserId.ToString()];
			if (UserRooms.Contains(RoomId))
			{
				return UserRooms[RoomId].RoomInfo;
			}
		}
	}
	return nullptr;
}

bool FOnlineChatMcp::GetMembers(const FUniqueNetId& UserId, const FChatRoomId& RoomId, TArray<TSharedRef<FChatRoomMember>>& OutMembers)
{
	OutMembers.Empty();

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		if (CachedRooms.Contains(UserId.ToString()))
		{
			const auto& UserRooms = CachedRooms[UserId.ToString()];
			if (UserRooms.Contains(RoomId))
			{
				for (const TPair<FString, TSharedRef<FChatRoomMemberMcp>>& MemberPair : UserRooms[RoomId].Members)
				{
					OutMembers.Add(MemberPair.Value);
				}
				return true;
			}
		}
	}
	return false;
}

TSharedPtr<FChatRoomMember> FOnlineChatMcp::GetMember(const FUniqueNetId& UserId, const FChatRoomId& RoomId, const FUniqueNetId& MemberId)
{
	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		if (CachedRooms.Contains(UserId.ToString()))
		{
			if (const FChatRoomMcp* Room = CachedRooms[UserId.ToString()].Find(RoomId))
			{
				if (const TSharedRef<FChatRoomMemberMcp>* Member = Room->Members.Find(MemberId.ToString()))
				{
					return *Member;
				}
			}
		}
	}
	return nullptr;
}

bool FOnlineChatMcp::GetLastMessages(const FUniqueNetId& UserId, const FChatRoomId& RoomId, int32 NumMessages, TArray<TSharedRef<FChatMessage>>& OutMessages)
{
	OutMessages.Empty();

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->MultiUserChat().IsValid())
	{
		if (CachedRooms.Contains(UserId.ToString()))
		{
			auto& UserRooms = CachedRooms[UserId.ToString()];
			if (const FChatRoomMcp* Room = UserRooms.Find(RoomId))
			{
				for (const TSharedRef<FChatMessageMcp>& LastMessage : Room->LastMessages)
				{
					OutMessages.Add(LastMessage);
				}
				return true;
			}
		}
	}
	return false;
}

void FOnlineChatMcp::DumpChatState() const
{
	UE_LOG_ONLINECHAT(Display, TEXT("------------ FOnlineChatMcp::DumpChatState ---------------"));
	// Chat rooms
	for (auto UserChatRooms : CachedRooms)
	{
		FString UserId = UserChatRooms.Key;
		UE_LOG_ONLINECHAT(Display, TEXT("UserId: %s"), *UserId);
		UE_LOG_ONLINECHAT(Display, TEXT(" Known Chatrooms: %d"), UserChatRooms.Value.Num());
		for (auto ChatRoomPair : UserChatRooms.Value)
		{
			FChatRoomId RoomId = ChatRoomPair.Key;
			FChatRoomMcp ChatRoom = ChatRoomPair.Value;
			UE_LOG_ONLINECHAT(Display, TEXT("  Room: %s"), *RoomId);
			UE_LOG_ONLINECHAT(Display, TEXT("  Xmpp: Owner: %s Subject: %s Private: %s"), *ChatRoom.RoomInfo->XmppRoomInfo.OwnerId, *ChatRoom.RoomInfo->XmppRoomInfo.Subject, ChatRoom.RoomInfo->XmppRoomInfo.bIsPrivate ? TEXT("true") : TEXT("false"));
			UE_LOG_ONLINECHAT(Display, TEXT("  Config: bPassReqd: %d Pass: %s"), ChatRoom.RoomInfo->RoomConfig.bPasswordRequired, *ChatRoom.RoomInfo->RoomConfig.Password);
			UE_LOG_ONLINECHAT(Display, TEXT("  Joined: %d"), ChatRoom.RoomInfo->bIsJoined);
			UE_LOG_ONLINECHAT(Display, TEXT("  NumMsgs: %d"), ChatRoom.LastMessages.Num());
			UE_LOG_ONLINECHAT(Display, TEXT("  NumMembers: %d"), ChatRoom.Members.Num());

			for (auto MemberPair : ChatRoom.Members)
			{
				FString MemberId = MemberPair.Key;
				TSharedRef<FChatRoomMemberMcp> RoomMember = MemberPair.Value;
				ensure(MemberId == RoomMember->UserId->ToString());
				UE_LOG_ONLINECHAT(Display, TEXT("   UserId: %s"), *MemberId);
				UE_LOG_ONLINECHAT(Display, TEXT("    Jid: %s Affil: %d"), *RoomMember->XmppChatMember.ToDebugString(), (int32)RoomMember->XmppChatMember.Affiliation);
				UE_LOG_ONLINECHAT(Display, TEXT("    Affil: %s Role: %s"), EXmppChatMemberAffiliation::ToString(RoomMember->XmppChatMember.Affiliation), EXmppChatMemberRole::ToString(RoomMember->XmppChatMember.Role));
				UE_LOG_ONLINECHAT(Display, TEXT("    Nick: %s Sanitized: %s"), *RoomMember->Nickname, *RoomMember->SanitizedNickname);
				UE_LOG_ONLINECHAT(Display, TEXT("    Resource: %s"), *RoomMember->Resource);
				UE_LOG_ONLINECHAT(Display, TEXT("    PendingMessages: %d"), RoomMember->PendingMessages.Num());
			}
		}
	}

	// Room joins
	for (auto UserRoomJoins : RoomJoins)
	{
		UE_LOG_ONLINECHAT(Display, TEXT("UserId: %s"), *UserRoomJoins.Key);
		UE_LOG_ONLINECHAT(Display, TEXT(" Cached Chatrooms: %d"), UserRoomJoins.Value.Num());
		for (auto RoomJoinPair : UserRoomJoins.Value)
		{
			UE_LOG_ONLINECHAT(Display, TEXT("  Room: %s"), *RoomJoinPair.Key);
			UE_LOG_ONLINECHAT(Display, TEXT("  Cache: [%s]"), *RoomJoinPair.Value.ToDebugString());
		}
	}

	// MUC state
	for (auto UserChatRooms : CachedRooms)
	{
		FString UserId = UserChatRooms.Key;
		UE_LOG_ONLINECHAT(Display, TEXT("UserId: %s"), *UserId);
		UE_LOG_ONLINECHAT(Display, TEXT(" MUC State:"));
		McpSubsystem->GetXmppConnection(FUniqueNetIdString(UserId))->MultiUserChat()->DumpMultiUserChatState();
	}

	UE_LOG_ONLINECHAT(Display, TEXT("---------- END FOnlineChatMcp::DumpChatState -------------"));
}

void FOnlineChatMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::HandleXmppConnectionCreated"));

	if (Connection->PrivateChat().IsValid())
	{
		OnXmppPrivateChatReceivedDelegateHandle = Connection->PrivateChat()->OnReceiveChat().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppPrivateChatReceived);
	}

	if (Connection->MultiUserChat().IsValid())
	{
		OnXmppRoomCreatedDelegateHandle = Connection->MultiUserChat()->OnRoomCreated().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomCreated);
		OnXmppRoomConfiguredDelegateHandle = Connection->MultiUserChat()->OnRoomConfigured().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomConfigured);
		OnXmppJoinPublicRoomDelegateHandle = Connection->MultiUserChat()->OnJoinPublicRoom().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppJoinPublicRoom);
		OnXmppJoinPrivateRoomDelegateHandle = Connection->MultiUserChat()->OnJoinPrivateRoom().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppJoinPrivateRoom);
		OnXmppExitRoomDelegateHandle = Connection->MultiUserChat()->OnExitRoom().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppExitRoom);
		OnXmppRoomMemberJoinDelegateHandle = Connection->MultiUserChat()->OnRoomMemberJoin().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomMemberJoin);
		OnXmppRoomMemberExitDelegateHandle = Connection->MultiUserChat()->OnRoomMemberExit().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomMemberExit);
		OnXmppRoomMemberChangedDelegateHandle = Connection->MultiUserChat()->OnRoomMemberChanged().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomMemberChanged);
		OnXmppRoomChatReceivedDelegateHandle = Connection->MultiUserChat()->OnRoomChatReceived().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppRoomChatReceived);
	}

	OnXmppLoginChangedDelegateHandle = Connection->OnLoginChanged().AddThreadSafeSP(this, &FOnlineChatMcp::OnXmppLoginChanged);
}

void FOnlineChatMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::HandleXmppConnectionRemoved"));

	if (Connection->PrivateChat().IsValid())
	{
		Connection->PrivateChat()->OnReceiveChat().Remove(OnXmppPrivateChatReceivedDelegateHandle);
	}

	if (Connection->MultiUserChat().IsValid())
	{
		Connection->MultiUserChat()->OnRoomCreated().Remove(OnXmppRoomCreatedDelegateHandle);
		Connection->MultiUserChat()->OnRoomConfigured().Remove(OnXmppRoomConfiguredDelegateHandle);
		Connection->MultiUserChat()->OnJoinPublicRoom().Remove(OnXmppJoinPublicRoomDelegateHandle);
		Connection->MultiUserChat()->OnJoinPrivateRoom().Remove(OnXmppJoinPrivateRoomDelegateHandle);
		Connection->MultiUserChat()->OnExitRoom().Remove(OnXmppExitRoomDelegateHandle);
		Connection->MultiUserChat()->OnRoomMemberJoin().Remove(OnXmppRoomMemberJoinDelegateHandle);
		Connection->MultiUserChat()->OnRoomMemberExit().Remove(OnXmppRoomMemberExitDelegateHandle);
		Connection->MultiUserChat()->OnRoomMemberChanged().Remove(OnXmppRoomMemberChangedDelegateHandle);
		Connection->MultiUserChat()->OnRoomChatReceived().Remove(OnXmppRoomChatReceivedDelegateHandle);
	}

	Connection->OnLoginChanged().Remove(OnXmppLoginChangedDelegateHandle);
}

void FOnlineChatMcp::HandleChatRoomMemberNameSanitized(bool bSuccess, const FString& SanitizedNickname, FString UserIdString, FChatRoomId RoomId, TSharedRef<FChatRoomMemberMcp> Member, FString Nickname)
{
	if (!Member->bSanitizingNickname || Nickname != Member->Nickname) return;

	TMap<FChatRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserIdString);
	if (!UserCachedRooms) return;

	FChatRoomMcp* Room = UserCachedRooms->Find(RoomId);
	if (!Room) return;

	// Check that the member is still in the room
	if (!Room->Members.Find(Member->UserId->ToString())) return;

	Member->bSanitizingNickname = false;
	Member->SanitizedNickname = bSuccess ? SanitizedNickname : Member->Nickname;

	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<FUniqueNetIdString>(UserIdString);
	TriggerOnChatRoomMemberJoinDelegates(*UserId, RoomId, *Member->GetUserId());

	for (auto PendingMessage : Member->PendingMessages)
	{
		PendingMessage->SetNickname(Member->SanitizedNickname);
		TriggerOnChatRoomMessageReceivedDelegates(*UserId, RoomId, PendingMessage);
	}

	Member->PendingMessages.Empty();
}

void FOnlineChatMcp::HandlePrivateMessageNameSanitized(bool bSuccess, const FString& SanitizedNickname, FString Nickname)
{
	if (SanitizingPrivateMessages.Contains(Nickname))
	{
		FSanitizedPrivateMessageNickname& PendingMessageInfo = SanitizingPrivateMessages[Nickname];
		PendingMessageInfo.SanitizedName = SanitizedNickname;
		for (auto MessagesByLocalUser : PendingMessageInfo.PendingMessages)
		{
			FUniqueNetIdString LocalUserId(MessagesByLocalUser.Key);
			TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(LocalUserId);
			if (XmppConnection.IsValid())
			{
				for (auto Message : MessagesByLocalUser.Value)
				{
					TriggerOnChatPrivateMessageReceivedDelegates(LocalUserId, Message);
				}
			}
		}
	}
}

void FOnlineChatMcp::OnXmppExitRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error)
{
	const TSharedRef<FUniqueNetIdString> UserId = MakeShared<FUniqueNetIdString>(Connection->GetUserJid().Id);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("OnlineChatMcp::OnXmppExitRoom - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	TriggerOnChatRoomExitDelegates(*UserId, RoomId, bSuccess, Error);

	TMap<FXmppRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserId->ToString());
	if (UserCachedRooms)
	{
		UserCachedRooms->Remove(RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppExitRoom - user doesn't exist"));
	}

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppExitRoom - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppExitRoom - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppJoinPrivateRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppJoinPrivateRoom - entered - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	if (bSuccess)
	{
		UpdateCachedXmppRoom(Connection, RoomId);
	}

	TriggerOnChatRoomJoinPrivateDelegates(*UserId, RoomId, bSuccess, Error);

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppJoinPrivateRoom - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppJoinPrivateRoom - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppJoinPublicRoom(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppJoinPublicRoom - entered - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	if (bSuccess)
	{
		UpdateCachedXmppRoom(Connection, RoomId);
	}

	TriggerOnChatRoomJoinPublicDelegates(*UserId, RoomId, bSuccess, Error);

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppJoinPublicRoom - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppJoinPublicRoom - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState)
{
	FString UserIdString = UserJid.Id;
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppLoginChanged user(%s) state(%s)"), *UserIdString, LoginState == EXmppLoginStatus::LoggedIn ? TEXT("LoggedIn") : TEXT("LoggedOut"));

	if (LoginState == EXmppLoginStatus::LoggedIn)
	{
		if (!bPastInitialLogin)
		{
			bPastInitialLogin = true;
			return;
		}

		if (RoomJoins.Contains(UserIdString))
		{
			const TSharedRef<FUniqueNetIdString> UserId = MakeShared<FUniqueNetIdString>(UserIdString);
			for (const TPair<FString, FOnlineChatMcpJoin>& PendingJoin : RoomJoins[UserIdString])
			{
				if (PendingJoin.Value.ChatRoomConfig.bPasswordRequired)
				{
					JoinPrivateRoom(*UserId, PendingJoin.Value.RoomId, PendingJoin.Value.Nickname, PendingJoin.Value.ChatRoomConfig);
				}
				else
				{
					JoinPublicRoom(*UserId, PendingJoin.Value.RoomId, PendingJoin.Value.Nickname, PendingJoin.Value.ChatRoomConfig);
				}
			}
		}
	}
	else if (LoginState == EXmppLoginStatus::LoggedOut)
	{
		const TSharedRef<FUniqueNetIdString> UserId = MakeShared<FUniqueNetIdString>(UserIdString);
		if (RoomJoins.Contains(UserIdString))
		{
			for (auto It = RoomJoins[UserIdString].CreateIterator(); It; ++It)
			{
				UE_LOG_ONLINECHAT(Verbose, TEXT("Removing room id:%s"), *It.Value().RoomId);
				It.RemoveCurrent();
			}
		}


		if (CachedRooms.Contains(UserIdString))
		{
			const FString Reason = TEXT("OnXmppLoginChanged: Room left");
			for (const TPair<FString, FChatRoomMcp>& CachedRoom : CachedRooms[UserIdString])
			{
				UE_LOG_ONLINECHAT(Verbose, TEXT("Removing cached room id:%s"), *CachedRoom.Key);
				TriggerOnChatRoomExitDelegates(*UserId, CachedRoom.Key, true, Reason);
			}
			CachedRooms.Remove(UserIdString);
		}
	}
}

void FOnlineChatMcp::OnXmppPrivateChatReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& FromJid, const TSharedRef<FXmppChatMessage>& XmppChatMsg)
{
	const FString UserIdString = Connection->GetUserJid().Id;
	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppPrivateChatReceived - entered - user(%s) sender(%s)"), *UserIdString, *FromJid.Id);

	if (!CanReceivePrivateMessageFromUser(FUniqueNetIdString(UserIdString), FromJid))
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppPrivateChatReceived - user(%s) sender(%s). Ignoring message for filtered user"), *UserIdString, *FromJid.Id);
		return;
	}

	const TSharedRef<FChatMessageMcp> ChatMessage = MakeShared<FChatMessageMcp>(*XmppChatMsg, true);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppPrivateChatReceived - user(%s) sender(%s) body(%s)"), *UserIdString, *FromJid.Id, *XmppChatMsg->Body);

	FString SanitizerExcludePlatform;
	int LocalUserNum = 0;
	IMessageSanitizerPtr MessageSanitizer = nullptr;

	if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(UserIdString), LocalUserNum))
	{
		MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
	}

	bool bPendingSanitization = false;
	if (MessageSanitizer.IsValid())
	{
		FString AppId;
		FString Platform;
		FromJid.ParseResource(AppId, Platform);

		if (Platform != SanitizerExcludePlatform)
		{
			FSanitizedPrivateMessageNickname* PendingSanitization = SanitizingPrivateMessages.Find(ChatMessage->GetNickname());
			bool bIsNew = false;
			if (PendingSanitization == nullptr)
			{
				PendingSanitization = &SanitizingPrivateMessages.Add(ChatMessage->GetNickname());
				bIsNew = true;
			}

			PendingSanitization->LastMessageReceivedTime = FPlatformTime::Seconds();
			if (bIsNew)
			{
				const FOnMessageProcessed MessageSanitizedDelegate = FOnMessageProcessed::CreateThreadSafeSP(this, &FOnlineChatMcp::HandlePrivateMessageNameSanitized, ChatMessage->GetNickname());
				MessageSanitizer->SanitizeMessage(ChatMessage->GetNickname(), MessageSanitizedDelegate);
			}

			// If we don't have a sanitized name yet, queue the message
			if (PendingSanitization->SanitizedName.IsEmpty())
			{
				PendingSanitization->PendingMessages.FindOrAdd(UserIdString).Add(ChatMessage);
				bPendingSanitization = true;
			}
			else
			{
				ChatMessage->SetNickname(PendingSanitization->SanitizedName);
			}
		}
	}

	if (!bPendingSanitization)
	{
		TriggerOnChatPrivateMessageReceivedDelegates(FUniqueNetIdString(UserIdString), ChatMessage);
	}

	UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppPrivateChatReceived - success - user(%s) sender(%s)"), *UserIdString, *FromJid.Id);
}

void FOnlineChatMcp::OnXmppRoomChatReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid, const TSharedRef<FXmppChatMessage>& XmppChatMsg)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	FString Nickname;
	FString MemberIdStr;
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(Nickname, MemberIdStr, Resource, MemberJid);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - user(%s) room(%s) - %s"), *UserId->ToString(), *RoomId, *XmppChatMsg->Body);

	TMap<FChatRoomId, FOnlineChatMcpJoin>* UserRoomJoins = RoomJoins.Find(UserId->ToString());
	FOnlineChatMcpJoin* RoomJoin = UserRoomJoins ? UserRoomJoins->Find(RoomId) : nullptr;

	TMap<FChatRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserId->ToString());
	FChatRoomMcp* ChatRoom = UserCachedRooms ? UserCachedRooms->Find(RoomId) : nullptr;

	// We are pending the join, so ignore any incoming messages (XMPP sends "Hello" etc. messages upon joining)
	if (RoomJoin && !ChatRoom) return;

	if (UserCachedRooms)
	{
		if (ChatRoom && !XmppChatMsg->FromJid.Resource.IsEmpty())
		{
			const TSharedRef<const FUniqueNetIdString> PeerUserId = MakeShared<const FUniqueNetIdString>(MemberJid.Id);

			if (!McpSubsystem->GetMcpFriendsService()->IsPlayerBlocked(*UserId, *PeerUserId))
			{
				const TSharedRef<FChatMessageMcp> ChatMessage = ChatRoom->AddXmppMessage(*XmppChatMsg);
				bool bMessagePending = false;

				const FXmppChatMemberPtr XmppRoomMember = Connection->MultiUserChat()->GetMember(RoomId, MemberJid);
				if (XmppRoomMember.IsValid())
				{
					const TSharedRef<FChatRoomMemberMcp>* ChatRoomMemberPtr = ChatRoom->Members.Find(MemberIdStr);
					if (ChatRoomMemberPtr)
					{
						const TSharedRef<FChatRoomMemberMcp> ChatRoomMember = *ChatRoomMemberPtr;
						if (ChatRoomMember->bSanitizingNickname)
						{
							bMessagePending = true;
							ChatRoomMember->PendingMessages.Add(ChatMessage);
							if (ChatRoomMember->PendingMessages.Num() > FChatRoomMemberMcp::MaxPendingSanitizationMessagesLength)
							{
								ChatRoomMember->PendingMessages.RemoveAt(0);
							}
						}
						else
						{
							if (!ChatRoomMember->SanitizedNickname.IsEmpty())
							{
								ChatRoomMember->Nickname = ChatRoomMember->SanitizedNickname;
							}
						}
					}
				}

				// Trigger the message received only if not pending sanitization
				if (!bMessagePending)
				{
					TriggerOnChatRoomMessageReceivedDelegates(*UserId, RoomId, ChatMessage);
				}

				UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - user(%s) room(%s) sender(%s) body(%s)"), *UserId->ToString(), *RoomId, *MemberJid.Id, *XmppChatMsg->Body);
				UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
				return;
			}
			else
			{
				UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - user(%s) sender(%s). Ignoring message for blocked user"), *UserId->ToString(), *MemberJid.Id);
			}
		}
		else
		{
			UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - room doesn't exist - room valid (%d) resource (%d)"), ChatRoom != nullptr, !XmppChatMsg->FromJid.Resource.IsEmpty());
		}
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - user doesn't exist"));
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomChatReceived - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
}

void FOnlineChatMcp::OnXmppRoomConfigured(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomConfigured - entered - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	if (bSuccess)
	{
		UpdateCachedXmppRoom(Connection, RoomId);
	}

	TriggerOnChatRoomConfiguredDelegates(*UserId, RoomId, bSuccess, Error);

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppRoomConfigured - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomConfigured - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppRoomCreated(const TSharedRef<IXmppConnection>& Connection, bool bSuccess, const FXmppRoomId& RoomId, const FString& Error)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomCreated - entered - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	if (bSuccess)
	{
		UpdateCachedXmppRoom(Connection, RoomId);
	}

	TriggerOnChatRoomCreatedDelegates(*UserId, RoomId, bSuccess, Error);

	if (bSuccess)
	{
		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppRoomCreated - success - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomCreated - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppRoomMemberChanged(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	FString Nickname;
	FString MemberIdStr;
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(Nickname, MemberIdStr, Resource, MemberJid);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberChanged - entered - user(%s) room(%s) "), *UserId->ToString(), *RoomId);

	TMap<FChatRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserId->ToString());
	FChatRoomMcp* ChatRoom = UserCachedRooms ? UserCachedRooms->Find(RoomId) : nullptr;

	const FXmppChatMemberPtr XmppRoomMember = Connection->MultiUserChat()->GetMember(RoomId, MemberJid);

	if (XmppRoomMember.IsValid() && ChatRoom)
	{
		bool bNeedSanitization = false;
		const TSharedRef<FChatRoomMemberMcp> Member = ChatRoom->UpdateXmppMember(*XmppRoomMember, bNeedSanitization);
		if (bNeedSanitization && !Member->bSanitizingNickname)
		{
			SanitizeRoomMember(Connection, RoomId, Member);
		}

		if (!Member->bSanitizingNickname)
		{
			TriggerOnChatRoomMemberUpdateDelegates(*UserId, RoomId, *Member->GetUserId());
		}

		UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberChanged - success - user(%s) room(%s) member(%s)"), *UserId->ToString(), *RoomId, *MemberJid.Id);
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberChanged - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
	}
}

void FOnlineChatMcp::OnXmppRoomMemberExit(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	FString Nickname;
	FString MemberIdStr;
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(Nickname, MemberIdStr, Resource, MemberJid);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberExit - entered - user(%s) room(%s) "), *UserId->ToString(), *RoomId);

	TMap<FChatRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserId->ToString());
	FChatRoomMcp* ChatRoom = UserCachedRooms ? UserCachedRooms->Find(RoomId) : nullptr;

	if (UserCachedRooms)
	{
		if (ChatRoom)
		{
			const TSharedRef<FChatRoomMemberMcp>* MemberPtr = ChatRoom->Members.Find(MemberIdStr);

			if (MemberPtr && !(*MemberPtr)->bSanitizingNickname)
			{
				TriggerOnChatRoomMemberExitDelegates(*UserId, RoomId, *(*MemberPtr)->GetUserId());
			}

			ChatRoom->Members.Remove(MemberIdStr);
			UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberExit - success - user(%s) room(%s) member(%s)"), *UserId->ToString(), *RoomId, *MemberIdStr);
			return;
		}
		else
		{
			UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberExit - room doesn't exist"));
		}
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberExit - user doesn't exist"));
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberExit - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
}

void FOnlineChatMcp::OnXmppRoomMemberJoin(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const FXmppUserJid& MemberJid)
{
	const TSharedRef<const FUniqueNetIdString> UserId = MakeShared<const FUniqueNetIdString>(Connection->GetUserJid().Id);

	FString Nickname;
	FString MemberIdStr;
	FString Resource;
	FChatRoomMemberMcp::ParseMemberJid(Nickname, MemberIdStr, Resource, MemberJid);

	UE_LOG_ONLINECHAT(VeryVerbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - entered - user(%s) room(%s)"), *UserId->ToString(), *RoomId);

	TMap<FChatRoomId, FOnlineChatMcpJoin>* UserRoomJoins = RoomJoins.Find(UserId->ToString());
	const FOnlineChatMcpJoin* RoomJoin = UserRoomJoins ? UserRoomJoins->Find(RoomId) : nullptr;

	TMap<FChatRoomId, FChatRoomMcp>* UserCachedRooms = CachedRooms.Find(UserId->ToString());
	FChatRoomMcp* ChatRoom = UserCachedRooms ? UserCachedRooms->Find(RoomId) : nullptr;


	// We are pending the join, so ignore any incoming messages (XMPP sends "Hello" etc. messages upon joining)
	if (RoomJoin && !ChatRoom) return;

	if (UserCachedRooms)
	{
		const FXmppChatMemberPtr XmppRoomMember = Connection->MultiUserChat()->GetMember(RoomId, MemberJid);
		if (XmppRoomMember.IsValid())
		{
			if (ChatRoom)
			{
				bool bNeedSanitization = false;
				TSharedRef<FChatRoomMemberMcp> Member = ChatRoom->UpdateXmppMember(*XmppRoomMember, bNeedSanitization);
				if (bNeedSanitization && !Member->bSanitizingNickname)
				{
					SanitizeRoomMember(Connection, RoomId, Member);
				}

				if (!Member->bSanitizingNickname)
				{
					TriggerOnChatRoomMemberJoinDelegates(*UserId, RoomId, *Member->GetUserId());
				}

				UE_LOG_ONLINECHAT(Verbose, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - success - user(%s) room(%s) member(%s)"), *UserId->ToString(), *RoomId, *MemberJid.Id);
				return;
			}
			else
			{
				UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - room doesn't exist"));
			}
		}
		else
		{
			UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - member doesn't exist"));
		}
	}
	else
	{
		UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - user doesn't exist"));
	}

	UE_LOG_ONLINECHAT(Warning, TEXT("FOnlineChatMcp::OnXmppRoomMemberJoin - failure - user(%s) room(%s)"), *UserId->ToString(), *RoomId);
}

void FOnlineChatMcp::SanitizeRoomMember(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId, const TSharedRef<FChatRoomMemberMcp>& Member)
{
	const FString UserIdString = Connection->GetUserJid().Id;

	// Skip sanitization for self
	if (UserIdString == Member->UserId->ToString()) return;

	int LocalUserNum = 0;
	IMessageSanitizerPtr MessageSanitizer = nullptr;
	FString SanitizerExcludePlatform;
	if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(UserIdString), LocalUserNum))
	{
		MessageSanitizer = McpSubsystem->GetMessageSanitizer(LocalUserNum, SanitizerExcludePlatform);
	}

	if (MessageSanitizer.IsValid())
	{
		FString AppId;
		FString Platform;
		Member->XmppChatMember.MemberJid.ParseResource(AppId, Platform);

		if (SanitizerExcludePlatform != Platform.ToLower())
		{
			ensure(!Member->bSanitizingNickname);
			ensure(Member->SanitizedNickname.IsEmpty());

			Member->bSanitizingNickname = true;
			const FOnMessageProcessed MessageSanitizedDelegate = FOnMessageProcessed::CreateThreadSafeSP(this, &FOnlineChatMcp::HandleChatRoomMemberNameSanitized, UserIdString, RoomId, Member, Member->Nickname);
			MessageSanitizer->SanitizeMessage(Member->Nickname, MessageSanitizedDelegate);
		}
	}
}

void FOnlineChatMcp::UpdateCachedXmppRoom(const TSharedRef<IXmppConnection>& Connection, const FXmppRoomId& RoomId)
{
	FChatRoomMcp& ChatRoom = CachedRooms.FindOrAdd(Connection->GetUserJid().Id).FindOrAdd(RoomId);

	FXmppRoomInfo XmppRoomInfo;
	Connection->MultiUserChat()->GetRoomInfo(RoomId, XmppRoomInfo);

	ChatRoom.RoomInfo = MakeShared<FChatRoomInfoMcp>(XmppRoomInfo);
	ChatRoom.RoomInfo->bIsJoined = true;

	TArray<FXmppChatMemberRef> XmppRoomMembers;
	Connection->MultiUserChat()->GetMembers(RoomId, XmppRoomMembers);
	for (const FXmppChatMemberRef& XmppRoomMember : XmppRoomMembers)
	{
		bool bNeedsSanitization = false;
		TSharedRef<FChatRoomMemberMcp> Member = ChatRoom.UpdateXmppMember(*XmppRoomMember, bNeedsSanitization);

		if (bNeedsSanitization && !Member->bSanitizingNickname && Member->SanitizedNickname.IsEmpty())
		{
			SanitizeRoomMember(Connection, RoomId, Member);
		}
	}

	TArray<TSharedRef<FXmppChatMessage>> XmppRoomMessages;
	Connection->MultiUserChat()->GetLastMessages(RoomId, -1, XmppRoomMessages); // -1 to get all messages
	for (const TSharedRef<FXmppChatMessage>& XmppRoomMessage : XmppRoomMessages)
	{
		ChatRoom.AddXmppMessage(*XmppRoomMessage);
	}
}

bool FOnlineChatMcp::CanReceivePrivateMessageFromUser(const FUniqueNetId& UserId, const FXmppUserJid& SenderJid) const
{
	if (McpSubsystem->GetMcpFriendsService()->IsPlayerBlocked(UserId, FUniqueNetIdString(SenderJid.Id))) return false;

	FString SenderAppId;
	FString SenderPlatform;
	SenderJid.ParseResource(SenderAppId, SenderPlatform);

	if (SenderAppId == McpSubsystem->GetAppId()) return true;
	if (bRestrictedGameOnly || RestrictedPlatforms.Contains(SenderPlatform)) return false;
	if (!bOwnerOnRestrictedPlatform) return true;
	return SenderPlatform != OwnersPlatform;
}

FXmppUserJid FOnlineChatMcp::GetChatRecipientJid(const FUniqueNetId& RecipientId) const
{
	// If not restricting to game only, just return the JID
	if (!bRestrictedGameOnly)
	{
		return FXmppUserJid(RecipientId.ToString());
	}

	// Try to find the JID for current game from roster
	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(RecipientId);
	if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
	{
		TArray<TSharedPtr<FXmppUserPresence>> RosterPresence = XmppConnection->Presence()->GetRosterPresence(RecipientId.ToString());
		for (const TSharedPtr<FXmppUserPresence>& Entry : RosterPresence)
		{
			if (Entry->AppId == McpSubsystem->GetAppId())
			{
				return Entry->UserJid;
			}
		}
	}

	// Fall-back to incoming JID
	return FXmppUserJid(RecipientId.ToString());
}
