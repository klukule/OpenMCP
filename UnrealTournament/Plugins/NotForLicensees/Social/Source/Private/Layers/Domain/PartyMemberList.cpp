// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "PartyMemberList.h"
#include "IFriendItem.h"
#include "FriendViewModel.h"
#include "GameAndPartyService.h"

class FPartyMemberListImpl
	: public FPartyMemberList
{
public:
	virtual int32 GetFriendList(TArray<TSharedPtr<FFriendViewModel>>& OutFriendsList) override
	{
		TArray<TSharedPtr<IFriendItem>> FriendItemList;
		FriendItemList = GamePartyInviteService.Pin()->GetPartyMembers();

		FriendItemList.Sort(FCompareGroupByName());
		for (const auto& FriendItem : FriendItemList)
		{
			OutFriendsList.Add(FriendViewModelFactory->Create(FriendItem.ToSharedRef()));
		}

		return 0;
	}

	DECLARE_DERIVED_EVENT(FPartyMemberList, IFriendList::FFriendsListUpdated, FFriendsListUpdated);

	virtual FFriendsListUpdated& OnFriendsListUpdated() override
	{
		return FriendsListUpdatedEvent;
	}

public:
	FFriendsListUpdated FriendsListUpdatedEvent;

private:
	void Initialize()
	{
		GamePartyInviteService.Pin()->OnPartyMembersChanged().AddSP(this, &FPartyMemberListImpl::HandleChatListUpdated);
	}

	void HandleChatListUpdated()
	{
		OnFriendsListUpdated().Broadcast();
	}

	FPartyMemberListImpl(const TSharedRef<IFriendViewModelFactory>& InFriendViewModelFactory,
	                     const TSharedRef<FGameAndPartyService>& InGamePartyInviteService)
		: FriendViewModelFactory(InFriendViewModelFactory)
		, GamePartyInviteService(InGamePartyInviteService) {}

private:
	TSharedRef<IFriendViewModelFactory> FriendViewModelFactory;
	TWeakPtr<FGameAndPartyService> GamePartyInviteService;
	friend FPartyMemberListFactory;
};

TSharedRef<FPartyMemberList> FPartyMemberListFactory::Create(
	const TSharedRef<IFriendViewModelFactory>& FriendViewModelFactory,
	const TSharedRef<FGameAndPartyService>& GamePartyInviteService)
{
	TSharedRef<FPartyMemberListImpl> ChatList(new FPartyMemberListImpl(FriendViewModelFactory, GamePartyInviteService));
	ChatList->Initialize();
	return ChatList;
}
