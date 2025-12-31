// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IAnalyticsProvider;

class FFriendsAndChatAnalytics
{
public:
	virtual ~FFriendsAndChatAnalytics() {}

	virtual void SetProvider(const TSharedPtr<IAnalyticsProvider>& InAnalyticsProvider) = 0;

	virtual void FireEvent_AcceptGameInvite(const FUniqueNetId& LocalUserId, const FUniqueNetId& ToUser) const = 0;
	virtual void FireEvent_RejectGameInvite(const FUniqueNetId& LocalUserId, const FUniqueNetId& ToUser) const = 0;
	virtual void FireEvent_SendGameInvite(const FUniqueNetId& LocalUserId, const FUniqueNetId& ToUser) const = 0;
	virtual void FireEvent_AddFriend(const FUniqueNetId& LocalUserId, const FString& FriendName, const FUniqueNetId& FriendId, EFindFriendResult::Type Result, bool bRecentPlayer) const = 0;
	virtual void FireEvent_FriendRequestAccepted(const FUniqueNetId& LocalUserId, const IFriendItem& Friend) const = 0;
	virtual void FireEvent_FriendRemoved(const FUniqueNetId& LocalUserId, const IFriendItem& Friend, const FString& RemoveReason) const = 0;
	virtual void FireEvent_PlayerBlocked(const FUniqueNetId& LocalUserId, const IFriendItem& Player) const = 0;
	virtual void FireEvent_PlayerUnblocked(const FUniqueNetId& LocalUserId, const IFriendItem& Player) const = 0;
	virtual void FireEvent_RecordToggleChat(const FUniqueNetId& LocalUserId, const FString& Channel, bool bEnabled) const = 0;

	virtual void RecordPrivateChat(const FString& ToUser) = 0;
	virtual void RecordChannelChat(const FString& ToChannel) = 0;

	virtual void FireEvent_FlushChatStats() = 0;
};

FACTORY(TSharedRef<class FFriendsAndChatAnalytics>, FFriendsAndChatAnalytics);
