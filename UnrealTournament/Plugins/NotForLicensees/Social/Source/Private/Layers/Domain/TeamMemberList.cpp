// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "TeamMemberList.h"
#include "IFriendItem.h"
#include "FriendViewModel.h"
#include "GameAndPartyService.h"

class FTeamMemberListImpl
	: public FTeamMemberList
{
public:
	virtual int32 GetFriendList(TArray<TSharedPtr<FFriendViewModel>>& OutFriendsList) override
	{
		TArray<TSharedPtr<IFriendItem>> FriendItemList;
		FriendItemList = GameAndPartyService.Pin()->GetTeamMembers();

		FriendItemList.Sort(FCompareGroupByName());
		for (const auto& FriendItem : FriendItemList)
		{
			OutFriendsList.Add(FriendViewModelFactory->Create(FriendItem.ToSharedRef()));
		}

		return OutFriendsList.Num();
	}

	DECLARE_DERIVED_EVENT(FTeamMemberList, IFriendList::FFriendsListUpdated, FFriendsListUpdated);

	virtual FFriendsListUpdated& OnFriendsListUpdated() override
	{
		return FriendsListUpdatedEvent;
	}

public:
	FFriendsListUpdated FriendsListUpdatedEvent;

private:
	void Initialize()
	{
		GameAndPartyService.Pin()->OnTeamMembersChanged().AddSP(this, &FTeamMemberListImpl::HandleChatListUpdated);
	}

	void HandleChatListUpdated()
	{
		OnFriendsListUpdated().Broadcast();
	}

	FTeamMemberListImpl(const TSharedRef<IFriendViewModelFactory>& InFriendViewModelFactory,
	                    const TSharedRef<FGameAndPartyService>& InGamePartyInviteService)
		: FriendViewModelFactory(InFriendViewModelFactory)
		, GameAndPartyService(InGamePartyInviteService) {}

private:
	TSharedRef<IFriendViewModelFactory> FriendViewModelFactory;
	TWeakPtr<FGameAndPartyService> GameAndPartyService;
	friend FTeamMemberListFactory;
};

TSharedRef<FTeamMemberList> FTeamMemberListFactory::Create(
	const TSharedRef<IFriendViewModelFactory>& FriendViewModelFactory,
	const TSharedRef<FGameAndPartyService>& GamePartyInviteService)
{
	TSharedRef<FTeamMemberListImpl> ChatList(new FTeamMemberListImpl(FriendViewModelFactory, GamePartyInviteService));
	ChatList->Initialize();
	return ChatList;
}
