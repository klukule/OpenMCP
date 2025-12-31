// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "OnlineChatInterface.h"
#include "OnlinePartyInterface.h"

DECLARE_DELEGATE_RetVal_OneParam(FString, FOnGetCharacterName, const TSharedRef<const FUniqueNetId>&);

class IGameAndPartyService
{
public:
	virtual bool IsInPartyChat() const = 0;
	virtual bool IsInGameChat() const = 0;
	virtual void EnablePartyChat(const FChatRoomId& ChatRoomID) = 0;
	virtual void DisablePartyChat() = 0;
	virtual void EnableGameChat() = 0;
	virtual void DisableGameChat() = 0;
	virtual void EnableLiveStreaming() = 0;
	virtual void DisableLiveStreaming() = 0;
	virtual void EnableTeamChat(const FChatRoomId& ChatRoomID) = 0;
	virtual void DisableTeamChat() = 0;
	virtual void AcceptGameInvite(const TSharedPtr<IFriendItem>& FriendItem) = 0;
	virtual bool SendPartyInvite(const FUniqueNetId& ToUser) = 0;
	virtual void AddCharacterNameDelgate(FOnGetCharacterName GetNameDelegate) = 0;
	virtual const TArray<TSharedPtr<class IFriendItem>>& GetPartyMembers() = 0;
	virtual const TArray<TSharedPtr<class IFriendItem>>& GetTeamMembers() = 0;

	DECLARE_EVENT_ThreeParams(IGameAndPartyService, FOnFriendsJoinPartyEvent, const FUniqueNetId& /*SenderId*/, const TSharedRef<class IOnlinePartyJoinInfo>& /*PartyJoinInfo*/, bool /*bIsFromInvite*/)
	virtual FOnFriendsJoinPartyEvent& OnFriendsJoinParty() = 0;

	DECLARE_EVENT_TwoParams(IFriendsAndChatManager, FOnSendGameInvitationRequestedEvent, const FUniqueNetId& /*LocalUserId*/, const FUniqueNetId& /*RecipientId*/);
	virtual FOnSendGameInvitationRequestedEvent& OnSendGameInvitationRequested() = 0;

	DECLARE_EVENT(IGameAndPartyService, FOnTeamMembersChangedEvent)
	virtual FOnTeamMembersChangedEvent& OnTeamMembersChanged() = 0;

	DECLARE_EVENT(IGameAndPartyService, FOnPartyMembersChangedEvent)
	virtual FOnPartyMembersChangedEvent& OnPartyMembersChanged() = 0;
};
