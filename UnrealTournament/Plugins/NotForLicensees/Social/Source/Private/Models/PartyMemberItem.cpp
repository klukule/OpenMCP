// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "PartyMemberItem.h"

const TSharedPtr<FOnlineFriend> FPartyMemberItem::GetOnlineFriend() const
{
	return nullptr;
}

const TSharedPtr<FOnlineUser> FPartyMemberItem::GetOnlineUser() const
{
	return nullptr;
}

const FString FPartyMemberItem::GetName() const
{
	return PartyMember->GetNickname();
}

const FText FPartyMemberItem::GetFriendLocation() const
{
	return FText::GetEmpty();
}

const FString FPartyMemberItem::GetAppId() const
{
	return TEXT("");
}

const FSlateBrush* FPartyMemberItem::GetPresenceBrush() const
{
	return nullptr;
}

FDateTime FPartyMemberItem::GetLastSeen() const
{
	return FDateTime::UtcNow();
}

const bool FPartyMemberItem::IsOnline() const
{
	return true;
}

const EOnlinePresenceState::Type FPartyMemberItem::GetOnlineStatus() const
{
	return EOnlinePresenceState::Online;
}

const TSharedRef<const FUniqueNetId> FPartyMemberItem::GetUniqueID() const
{
	return PartyMember->GetUserId();
}

const EFriendsDisplayLists::Type FPartyMemberItem::GetListType() const
{
	return EFriendsDisplayLists::MAX_None;
}

void FPartyMemberItem::SetOnlineFriend(TSharedPtr<FOnlineFriend> InOnlineFriend) {}

void FPartyMemberItem::SetOnlineUser(TSharedPtr<FOnlineUser> InOnlineUser) {}

void FPartyMemberItem::ClearUpdated() {}

bool FPartyMemberItem::IsUpdated()
{
	return false;
}

void FPartyMemberItem::SetPendingAccept() {}

bool FPartyMemberItem::IsPendingAccepted() const
{
	return false;
}

bool FPartyMemberItem::IsGameRequest() const
{
	return false;
}

bool FPartyMemberItem::IsGameJoinable() const
{
	return false;
}

bool FPartyMemberItem::CanInvite() const
{
	return false;
}

bool FPartyMemberItem::IsInParty() const
{
	return false;
}

bool FPartyMemberItem::CanJoinParty() const
{
	return false;
}

TSharedPtr<const FUniqueNetId> FPartyMemberItem::GetGameSessionId() const
{
	return nullptr;
}

TSharedPtr<IOnlinePartyJoinInfo> FPartyMemberItem::GetPartyJoinInfo() const
{
	return nullptr;
}

void FPartyMemberItem::SetPendingInvite() {}

void FPartyMemberItem::SetPendingDelete() {}

bool FPartyMemberItem::IsPendingDelete() const
{
	return false;
}

EInviteStatus::Type FPartyMemberItem::GetInviteStatus()
{
	return EInviteStatus::Unknown;
}

void FPartyMemberItem::SetWebImageService(const TSharedRef<class FWebImageService>& WebImageService) {}
