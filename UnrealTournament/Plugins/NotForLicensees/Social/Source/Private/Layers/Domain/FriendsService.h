// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FFriendsService
	: public IFriendsService
	, public TSharedFromThis<FFriendsService>
{
public:
	virtual ~FFriendsService() {};

	virtual void Login() = 0;
	virtual void Logout() = 0;

	virtual TSharedPtr<const FUniqueNetId> CreateUniquePlayerId(const FString InUserID) = 0;

	virtual TSharedPtr<IFriendItem> FindBlockedPlayer(const FUniqueNetId& InUserID) = 0;

	virtual void AddRecentPlayerNamespace(const FString& Namespace) = 0;

	virtual FString GetUserNickname() const = 0;

	virtual FString GetUserAppId() const = 0;

	virtual FString GetSystemAppId() const = 0;

	virtual EOnlinePresenceState::Type GetOnlineStatus() = 0;

	virtual void SetUserIsOnline(EOnlinePresenceState::Type OnlineState) = 0;

	virtual bool IsFriendInSameSession(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual bool IsFriendInSameParty(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual bool IsChatAllowed(const FUniqueNetId& RecipientId) const = 0;

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual void QueryImportableFriends() = 0;


	DECLARE_EVENT_OneParam(FFriendsService, FOnAddToast, const FText)

	virtual FOnAddToast& OnAddToast() = 0;
};

FACTORY(TSharedRef< FFriendsService >, FFriendsService, const TSharedRef<class FOSSScheduler>& OSSScheduler, const TSharedRef<class FChatNotificationService>& NotificationService, const TSharedRef<class FWebImageService>& WebImageService);
