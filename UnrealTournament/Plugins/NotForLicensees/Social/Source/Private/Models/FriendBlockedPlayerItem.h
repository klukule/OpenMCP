// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendItem.h"

class FFriendBlockedPlayerItem : public IFriendItem
{
public:
	FFriendBlockedPlayerItem(TSharedPtr<FOnlineBlockedPlayer> InBlockedPlayer)
		: BlockedPlayer(InBlockedPlayer) {}

	FFriendBlockedPlayerItem(const TSharedPtr<const FUniqueNetId> InUniqueID, const FText InUsername)
		: UniqueID(InUniqueID)
		, Username(InUsername) {}

public:
	virtual const TSharedPtr<FOnlineUser> GetOnlineUser() const override;

	virtual const TSharedPtr<FOnlineFriend> GetOnlineFriend() const override;

	virtual const FString GetName() const override;

	virtual const FText GetFriendLocation() const override;

	virtual const FString GetAppId() const override;

	virtual const FSlateBrush* GetPresenceBrush() const override;

	virtual FDateTime GetLastSeen() const override;

	virtual const bool IsOnline() const override;

	virtual const EOnlinePresenceState::Type GetOnlineStatus() const override;

	virtual const TSharedRef<const FUniqueNetId> GetUniqueID() const override;

	virtual const EFriendsDisplayLists::Type GetListType() const override;

	virtual void SetOnlineFriend(TSharedPtr<FOnlineFriend> InOnlineFriend) override;

	virtual void SetOnlineUser(TSharedPtr<FOnlineUser> InOnlineFriend) override;

	virtual void ClearUpdated() override;

	virtual bool IsUpdated() override;

	virtual void SetPendingInvite() override;

	virtual void SetPendingAccept() override;

	virtual void SetPendingDelete() override;

	virtual bool IsPendingDelete() const override;

	virtual bool IsPendingAccepted() const override;

	virtual bool IsGameRequest() const override;

	virtual bool IsGameJoinable() const override;

	virtual bool IsInParty() const override;

	virtual bool CanJoinParty() const override;

	virtual bool CanInvite() const override;

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const override;

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo() const override;

	virtual EInviteStatus::Type GetInviteStatus() override;

	virtual void SetWebImageService(const TSharedRef<class FWebImageService>& WebImageService) override;

private:
	FFriendBlockedPlayerItem() {};

private:
	TSharedPtr<FOnlineBlockedPlayer> BlockedPlayer;
	TSharedPtr<FOnlineUser> OnlineUser;
	const TSharedPtr<const FUniqueNetId> UniqueID;
	FText Username;
};
