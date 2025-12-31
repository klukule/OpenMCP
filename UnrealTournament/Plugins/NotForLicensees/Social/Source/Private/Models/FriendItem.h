// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendItem.h"

class FFriendItem : public IFriendItem
{
public:
	const static FString LauncherAppIds;
	const static FString FortniteAppIds;
	const static FString FortniteLiveAppIds;
	const static FString FortnitePublicTestAppIds;
	const static FString UnrealTournamentAppIds;

	FFriendItem(TSharedPtr<FOnlineFriend> InOnlineFriend, TSharedPtr<FOnlineUser> InOnlineUser, EFriendsDisplayLists::Type InListType)
		: bIsUpdated(true)
		, GroupName(TEXT(""))
		, OnlineFriend(InOnlineFriend)
		, OnlineUser(InOnlineUser)
		, UniqueID(InOnlineUser->GetUserId())
		, ListType(InListType)
		, bIsPendingAccepted(false)
		, bIsPendingInvite(false)
		, bIsPendingDelete(false) {}

	FFriendItem(const FString& InGroupName)
		: GroupName(InGroupName) {}

	static FString GetNameByActivePlatform(TSharedPtr<FOnlineFriend> InOnlineFriend, TSharedPtr<FOnlineUser> InOnlineUser);

public:
	virtual bool IsPCPlatform() const override;

	virtual const TSharedPtr<FOnlineUser> GetOnlineUser() const override;

	virtual const TSharedPtr<FOnlineFriend> GetOnlineFriend() const override;

	virtual const FString GetName() const override;

	virtual const FText GetFriendLocation() const override;

	virtual const FString GetAppId() const override;

	virtual const FSlateBrush* GetPresenceBrush() const override;

	virtual FDateTime GetLastSeen() const override;

	virtual const bool IsOnline() const override;

	virtual const EOnlinePresenceState::Type GetOnlineStatus() const override;

	virtual bool IsGameJoinable() const override;

	virtual bool IsInParty() const override;

	virtual bool CanJoinParty() const override;

	virtual bool CanInvite() const override;

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const override;

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo() const override;

	virtual const TSharedRef<const FUniqueNetId> GetUniqueID() const override;

	virtual const EFriendsDisplayLists::Type GetListType() const override;

	virtual void SetOnlineFriend(TSharedPtr<FOnlineFriend> InOnlineFriend) override;

	virtual void SetOnlineUser(TSharedPtr<FOnlineUser> InOnlineUser) override;

	virtual void ClearUpdated() override;

	virtual bool IsUpdated() override;

	virtual void SetPendingInvite() override;

	virtual void SetPendingAccept() override;

	virtual void SetPendingDelete() override;

	virtual bool IsPendingDelete() const override;

	virtual bool IsPendingAccepted() const override;

	virtual bool IsGameRequest() const override;

	virtual EInviteStatus::Type GetInviteStatus() override;

	virtual void SetWebImageService(const TSharedRef<class FWebImageService>& WebImageService) override;

protected:
	FFriendItem()
		: bIsUpdated(true)
		, GroupName(TEXT("")) {};

private:
	bool bIsUpdated;

	const FString GroupName;

	TSharedPtr<FOnlineFriend> OnlineFriend;

	TSharedPtr<FOnlineUser> OnlineUser;

	TSharedPtr<const FUniqueNetId> UniqueID;

	EFriendsDisplayLists::Type ListType;

	bool bIsPendingAccepted;

	bool bIsPendingInvite;

	bool bIsPendingDelete;

	TSharedPtr<FWebImageService> WebImageService;
};
