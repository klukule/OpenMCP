// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsNavigationService.h"
#include "FriendsService.h"

class FFriendsNavigationServiceImpl
	: public FFriendsNavigationService
{
public:
	virtual void ChangeViewChannel(EChatMessageType::Type ChannelSelected) override
	{
		OnChatViewChanged().Broadcast(ChannelSelected);
	}

	virtual void ChangeChatChannel(EChatMessageType::Type ChannelSelected) override
	{
		OnChatChannelChanged().Broadcast(ChannelSelected);
	}

	virtual void CycleChatChannel(bool bReverse) override
	{
		OnCycleChatTabEvent().Broadcast(bReverse);
	}

	virtual void SetOutgoingChatFriend(TSharedRef<IFriendItem> FriendItem, bool SetChannel, bool bSetFocus) override
	{
		if (FriendItem->GetInviteStatus() == EInviteStatus::Accepted)
		{
			if (SetChannel)
			{
				ChangeViewChannel(EChatMessageType::Whisper);
			}
			OnChatFriendSelected().Broadcast(FriendItem, bSetFocus);
		}
	}

	virtual void SetOutgoingChatFriend(const FUniqueNetId& InUserID, bool bSetFocus) override
	{
		TSharedPtr<IFriendItem> FoundFriend = FriendsService->FindUser(InUserID);
		if (FoundFriend.IsValid())
		{
			SetOutgoingChatFriend(FoundFriend.ToSharedRef(), true, bSetFocus);
		}
	}

	virtual bool IsInGame() const override
	{
		return InGame;
	}


	virtual void HandlePageKey(bool bPageUp) override
	{
		OnPageKeyEvent().Broadcast(bPageUp);
	}

	DECLARE_DERIVED_EVENT(FFriendsNavigationServiceImpl, FFriendsNavigationService::FOnPageKeyEvent, FOnPageKeyEvent)

	virtual FOnPageKeyEvent& OnPageKeyEvent() override
	{
		return PageKeyEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsNavigationServiceImpl, IFriendsNavigationService::FViewChangedEvent, FViewChangedEvent);

	virtual FViewChangedEvent& OnChatViewChanged() override
	{
		return ViewChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsNavigationServiceImpl, IFriendsNavigationService::FChannelChangedEvent, FChannelChangedEvent);

	virtual FChannelChangedEvent& OnChatChannelChanged() override
	{
		return ChannelChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsNavigationServiceImpl, IFriendsNavigationService::FFriendSelectedEvent, FFriendSelectedEvent);

	virtual FFriendSelectedEvent& OnChatFriendSelected() override
	{
		return FriendSelectedEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsNavigationServiceImpl, IFriendsNavigationService::FCycleChatTabEvent, FCycleChatTabEvent)

	virtual FCycleChatTabEvent& OnCycleChatTabEvent() override
	{
		return CycleChatTabEvent;
	}

private:
	void Initialize() {}

	FFriendsNavigationServiceImpl(const TSharedRef<class FFriendsService>& InFriendsService, bool InIsInGame)
		: FriendsService(InFriendsService)
		, InGame(InIsInGame) {}

private:
	FOnPageKeyEvent PageKeyEvent;
	FViewChangedEvent ViewChangedEvent;
	FChannelChangedEvent ChannelChangedEvent;
	FFriendSelectedEvent FriendSelectedEvent;
	FCycleChatTabEvent CycleChatTabEvent;

	TSharedRef<FFriendsService> FriendsService;
	bool InGame;

	friend FFriendsNavigationServiceFactory;
};

TSharedRef<FFriendsNavigationService> FFriendsNavigationServiceFactory::Create(const TSharedRef<class FFriendsService>& FriendsService, bool InIsInGame)
{
	TSharedRef<FFriendsNavigationServiceImpl> Service = MakeShareable(new FFriendsNavigationServiceImpl(FriendsService, InIsInGame));
	Service->Initialize();
	return Service;
}
