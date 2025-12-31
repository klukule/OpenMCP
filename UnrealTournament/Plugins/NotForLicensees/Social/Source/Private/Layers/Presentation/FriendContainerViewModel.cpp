// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendContainerViewModel.h"
#include "FriendViewModel.h"
#include "FriendsStatusViewModel.h"
#include "FriendListViewModel.h"
#include "FriendsUserViewModel.h"
#include "ClanCollectionViewModel.h"
#include "ClanRepository.h"
#include "IFriendList.h"
#include "FriendsNavigationService.h"

#include "FriendsService.h"
#include "MessageService.h"
#include "GameAndPartyService.h"
#include "ChatSettingsService.h"

class FriendContainerViewModelmpl
	: public FFriendContainerViewModel
{
public:
	virtual TSharedRef<class FFriendsUserViewModel> GetUserViewModel() override
	{
		return FFriendsUserViewModelFactory::Create(FriendsService, WebImageService);
	}

	virtual TSharedRef<FFriendsStatusViewModel> GetStatusViewModel() override
	{
		return FFriendsStatusViewModelFactory::Create(FriendsService);
	}

	virtual TSharedRef<FFriendListViewModel> GetFriendListViewModel(EFriendsDisplayLists::Type ListType) override
	{
		return FFriendListViewModelFactory::Create(FriendsListFactory->Create(ListType), ListType, ChatSettingService);
	}

	virtual TSharedRef<FClanCollectionViewModel> GetClanCollectionViewModel() override
	{
		return FClanCollectionViewModelFactory::Create(ClanRepository, FriendsListFactory, ChatSettingService);
	}

	virtual TSharedRef<class FChatSettingsService> GetChatSettingsService() override
	{
		return ChatSettingService;
	}

	virtual void RequestFriend(const FText& FriendName) const override
	{
		FriendsService->QueryUserByExternalName(
			FriendName,
			FFriendsService::FOnQueryUserByExternalNameComplete::CreateSP(this, &FriendContainerViewModelmpl::OnQueryUserByExternalNameComplete)
		);
	}

	void OnQueryUserByExternalNameComplete(const FText& FriendName, bool bFoundExternal, bool bFoundMapped, const TSharedPtr<const FUniqueNetId>& UserMapped)
	{
		if (UserMapped.IsValid())
		{
			FriendsService->RequestFriendById(UserMapped.ToSharedRef(), FriendName.ToString());
		}
		else
		{
			FriendsService->RequestFriendByName(FriendName, bFoundExternal);
		}
	}

	virtual EVisibility GetGlobalChatButtonVisibility() const override
	{
		FString ChatRoomID;
		return MessageService->GetGlobalChatRoomId(ChatRoomID) && GameAndPartyService->IsInLauncher() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	virtual void DisplayGlobalChatWindow() override
	{
		if (MessageService->IsInGlobalChat())
		{
			MessageService->OpenGlobalChat();
			NavigationService->ChangeViewChannel(EChatMessageType::Global);
		}
		else
		{
			if (!MessageService->OnChatPublicRoomJoined().IsBound())
			{
				MessageService->OnChatPublicRoomJoined().AddSP(this, &FriendContainerViewModelmpl::OnGlobalChatRoomJoined);
			}

			FString ChatRoomID;
			MessageService->GetGlobalChatRoomId(ChatRoomID);
			MessageService->JoinPublicRoom(ChatRoomID);
			bIsOpeningGlobalChat = true;
		}
	}

	void OnGlobalChatRoomJoined(const FString& ChatRoomID)
	{
		if (bIsOpeningGlobalChat)
		{
			MessageService->OpenGlobalChat();
			NavigationService->ChangeViewChannel(EChatMessageType::Global);
		}
		bIsOpeningGlobalChat = false;
	}

	virtual const FString GetName() const override
	{
		FString Nickname = FriendsService->GetUserNickname();
		return Nickname;
	}

	virtual void OpenConfirmDialog(FText Description, TSharedPtr<FFriendViewModel> FriendViewModel) override
	{
		ConfirmFriendViewModel = FriendViewModel;
		ConfirmDescription = Description;
		ConfirmVisibility = EVisibility::Visible;
	}

	virtual FText GetConfirmDescription() const override
	{
		return ConfirmDescription;
	}

	virtual EVisibility GetConfirmVisibility() const override
	{
		return ConfirmVisibility;
	}

	virtual void OnConfirm() override
	{
		if (ConfirmFriendViewModel.IsValid())
		{
			ConfirmFriendViewModel->ConfirmAction();
		}
		ConfirmVisibility = EVisibility::Collapsed;
	}

	virtual void OnCancel() override
	{
		if (ConfirmFriendViewModel.IsValid())
		{
			ConfirmFriendViewModel->CancelAction();
		}
		ConfirmVisibility = EVisibility::Collapsed;
	}

	virtual void SetIsWindowed(bool bInIsWindowed) override
	{
		bIsWindowed = bInIsWindowed;
	}

	virtual bool GetIsWindowed() override
	{
		return bIsWindowed;
	}

	virtual void SetActionMenuOpen(bool IsOpen) override
	{
		bIsActionMenuOpen = IsOpen;
	}

	virtual bool IsActionMenuOpen() const override
	{
		return bIsActionMenuOpen;
	}

	DECLARE_DERIVED_EVENT(FriendContainerViewModelmpl, FFriendContainerViewModel::FActionMenuOpeningEvent, FActionMenuOpeningEvent)

	virtual FActionMenuOpeningEvent& OnActionMenuOpening()
	{
		return ActionMenuOpeningEvent;
	}

	DECLARE_DERIVED_EVENT(FriendContainerViewModelmpl, FFriendContainerViewModel::FCloseActionMenuEvent, FCloseActionMenuEvent)

	virtual FCloseActionMenuEvent& OnCloseActionMenu()
	{
		return CloseActionMenuEvent;
	}

	~FriendContainerViewModelmpl()
	{
		Uninitialize();
	}

private:
	void Uninitialize()
	{
		NavigationService->OnChatViewChanged().RemoveAll(this);
		MessageService->OnChatPublicRoomJoined().RemoveAll(this);
	}

	FriendContainerViewModelmpl(
		const TSharedRef<FFriendsService>& InFriendsService,
		const TSharedRef<FGameAndPartyService>& InGameAndPartyService,
		const TSharedRef<FMessageService>& InMessageService,
		const TSharedRef<IClanRepository>& InClanRepository,
		const TSharedRef<IFriendListFactory>& InFriendsListFactory,
		const TSharedRef<FFriendsNavigationService>& InNavigationService,
		const TSharedRef<FWebImageService>& InWebImageService,
		const TSharedRef<FChatSettingsService>& InChatSettingService
	)
		: FriendsService(InFriendsService)
		, GameAndPartyService(InGameAndPartyService)
		, MessageService(InMessageService)
		, ClanRepository(InClanRepository)
		, FriendsListFactory(InFriendsListFactory)
		, NavigationService(InNavigationService)
		, WebImageService(InWebImageService)
		, ChatSettingService(InChatSettingService)
		, ConfirmVisibility(EVisibility::Collapsed)
		, bIsWindowed(false)
		, bIsOpeningGlobalChat(false)
		, bIsActionMenuOpen(false) {}

private:
	TSharedRef<FFriendsService> FriendsService;
	TSharedRef<FGameAndPartyService> GameAndPartyService;
	TSharedRef<FMessageService> MessageService;
	TSharedRef<IClanRepository> ClanRepository;
	TSharedRef<IFriendListFactory> FriendsListFactory;
	TSharedRef<FFriendsNavigationService> NavigationService;
	TSharedRef<FWebImageService> WebImageService;
	TSharedRef<FChatSettingsService> ChatSettingService;

	EVisibility ConfirmVisibility;
	FText ConfirmDescription;
	TSharedPtr<FFriendViewModel> ConfirmFriendViewModel;
	bool bIsWindowed;
	bool bIsOpeningGlobalChat;
	bool bIsActionMenuOpen;
	FActionMenuOpeningEvent ActionMenuOpeningEvent;
	FCloseActionMenuEvent CloseActionMenuEvent;

private:
	friend FFriendContainerViewModelFactory;
};

TSharedRef<FFriendContainerViewModel> FFriendContainerViewModelFactory::Create(
	const TSharedRef<FFriendsService>& FriendsService,
	const TSharedRef<FGameAndPartyService>& GameAndPartyService,
	const TSharedRef<FMessageService>& MessageService,
	const TSharedRef<IClanRepository>& ClanRepository,
	const TSharedRef<IFriendListFactory>& FriendsListFactory,
	const TSharedRef<FFriendsNavigationService>& NavigationService,
	const TSharedRef<FWebImageService>& WebImageService,
	const TSharedRef<FChatSettingsService>& ChatSettingService
)
{
	TSharedRef<FriendContainerViewModelmpl> ViewModel(new FriendContainerViewModelmpl(FriendsService, GameAndPartyService, MessageService, ClanRepository, FriendsListFactory, NavigationService, WebImageService, ChatSettingService));
	return ViewModel;
}
