// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once
#include "IFriendItem.h"

class IFriendsService
{
public:
	virtual int32 GetFilteredFriendsList(TArray<TSharedPtr<IFriendItem>>& OutFriendsList) = 0;
	virtual TArray<TSharedPtr<IFriendItem>>& GetRecentPlayerList() = 0;
	virtual TArray<TSharedPtr<IFriendItem>>& GetBlockedPlayerList() = 0;
	virtual TArray<TSharedPtr<IFriendItem>>& GetExternalPlayerList() = 0;
	virtual void AcceptFriend(TSharedPtr<IFriendItem> FriendItem) = 0;
	virtual void RequestFriendByName(const FText& FriendName, bool bFoundExternal) = 0;
	virtual void RequestFriendById(const TSharedRef<const FUniqueNetId>& FriendId, const FString& DisplayName) = 0;
	virtual void DeleteFriend(TSharedPtr<IFriendItem> FriendItem, EFriendActionType::Type DeleteReason) = 0;
	virtual void BlockPlayer(TSharedPtr<IFriendItem> FriendItem) = 0;
	virtual void UnblockPlayer(TSharedPtr<IFriendItem> FriendItem) = 0;
	virtual bool IsPlayerBlocked(const TSharedRef<const FUniqueNetId>& UserId) = 0;
	virtual void MutePlayer(const TSharedRef<const FUniqueNetId>& UserId) = 0;
	virtual void UnmutePlayer(const TSharedRef<const FUniqueNetId>& UserId) = 0;
	virtual bool IsPlayerMuted(const TSharedRef<const FUniqueNetId>& UserId) = 0;
	virtual void UnMuteAll() = 0;
	virtual TSharedPtr<IFriendItem> FindRecentPlayer(const FUniqueNetId& InUserID) = 0;
	virtual TSharedPtr<IFriendItem> FindUser(const FUniqueNetId& InUserID) = 0;
	virtual TSharedPtr<IFriendItem> FindUser(const TSharedRef<const FUniqueNetId>& InUserID) = 0;


	DECLARE_EVENT(IFriendsService, FOnFriendsUpdated)
	virtual FOnFriendsUpdated& OnFriendsListUpdated() = 0;

	DECLARE_DELEGATE_FourParams(FOnQueryUserByExternalNameComplete, const FText& /*ExternalName*/, bool /*bFoundExternal*/, bool /*bFoundMapped*/, const TSharedPtr<const FUniqueNetId>& /*UserMapped*/);
	virtual void QueryUserByExternalName(const FText& ExternalName, const FOnQueryUserByExternalNameComplete& CompletionDelegate) = 0;
};
