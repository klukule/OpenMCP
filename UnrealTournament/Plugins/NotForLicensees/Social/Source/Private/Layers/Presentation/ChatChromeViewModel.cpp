// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatChromeViewModel.h"
#include "FriendsNavigationService.h"
#include "GameAndPartyService.h"
#include "ChatViewModel.h"
#include "ChatEntryViewModel.h"
#include "IChatSettingsService.h"
#include "ChatChromeTabViewModel.h"
#include "ChatSettingsViewModel.h"
#include "ChatDisplayService.h"
#include "ChatSettingsService.h"
#include "ChatTipViewModel.h"
#include "FriendsChatMarkupService.h"

#define LOCTEXT_NAMESPACE ""

class FChatChromeViewModelImpl
	: public FChatChromeViewModel
{
public:
	virtual void AddTab(const TSharedRef<FChatChromeTabViewModel>& Tab) override
	{
		Tabs.Add(Tab);

		if (ChatDisplayService->HideChatChrome())
		{
			if (Tab->GetTabID() == EChatMessageType::Combined)
			{
				ActivateTab(Tab);
				Tab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
			}
		}
		if (!ActiveTab.IsValid() && Tab->IsTabVisible())
		{
			ActivateTab(Tab);
		}
	}

	virtual void ActivateTab(const TSharedRef<FChatChromeTabViewModel>& Tab, bool GiveFocus = false) override
	{
#if PLATFORM_PS4
		GiveFocus = false;
#endif

		if (ActiveTab.IsValid())
		{
			ActiveTab->GetChatViewModel()->SetIsActive(false);
		}
		ActiveTab = Tab;
		ActiveTab->GetChatViewModel()->SetIsActive(true);
		ActiveTab->ClearPendingMessages();

		if (GiveFocus && ChatDisplayService->IsChatMinimized())
		{
			SetChatMinimized(false);
		}

		if (GiveFocus)
		{
			ChatEntryViewModel->SetFocus();
		}

		for (const auto& EachTab : Tabs)
		{
			if (EachTab->HasPendingMessages())
			{
				OnPlayNotification().Broadcast(EachTab->GetTabID());
				break;
			}
		}

		ChatEntryViewModel->SetChatViewModel(ActiveTab->GetChatViewModel().ToSharedRef());
		GetVisibleTabs();
		OnActiveTabChanged().Broadcast();
	}

	virtual TSharedPtr<FChatChromeTabViewModel> GetActiveTab() const override
	{
		return ActiveTab;
	}

	virtual TArray<TSharedRef<FChatChromeTabViewModel>>& GetAllTabs() override
	{
		return Tabs;
	}

	virtual TArray<TSharedRef<FChatChromeTabViewModel>>& GetVisibleTabs() override
	{
		VisibleTabs.Empty();
		for (TSharedRef<FChatChromeTabViewModel> Tab : Tabs)
		{
			if (Tab->IsTabVisible())
			{
				if (!ChatDisplayService->HideChatChrome() || Tab->GetTabID() == EChatMessageType::Combined)
				{
					VisibleTabs.Add(Tab);
				}
			}
		}
		return VisibleTabs;
	}

	virtual TSharedPtr<FChatSettingsViewModel> GetChatSettingsViewModel() override
	{
		if (!ChatSettingsViewModel.IsValid())
		{
			ChatSettingsViewModel = FChatSettingsViewModelFactory::Create(ChatSettingsService);
		}
		return ChatSettingsViewModel;
	}

	virtual bool HasValidChat() const override
	{
		return MessageService->GetMessages().Num() > 0 || VisibleTabs.Num() > 1 || (ActiveTab.IsValid() && (ActiveTab->GetOutgoingChannel() != EChatMessageType::Whisper || ActiveTab->GetChatViewModel()->GetSelectedFriendViewModel().IsValid()));
	}

	virtual bool IsActive() const override
	{
		return ChatDisplayService->IsActive();
	}

	virtual EVisibility GetHeaderVisibility() const override
	{
		return ChatDisplayService->GetChatHeaderVisibiliy();
	}

	virtual EVisibility GetChatWindowVisibility() const override
	{
		return ChatDisplayService->GetChatWindowVisibiliy();
	}

	virtual EVisibility GetChatMinimizedVisibility() const override
	{
		return ChatDisplayService->GetChatMinimizedVisibility();
	}

	virtual EVisibility GetMinimizedButtonVisibility() const override
	{
		return !ChatDisplayService->IsChatMinimizeEnabled() || ChatDisplayService->IsChatMinimized() ? EVisibility::Collapsed : EVisibility::Visible;
	}

	virtual EVisibility GetMaximizedButtonVisibility() const override
	{
		return ChatDisplayService->IsChatMinimizeEnabled() && ChatDisplayService->IsChatMinimized() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	virtual EVisibility GetOutgoingChannelVisibility() const override
	{
		if (ActiveTab.IsValid() && ActiveTab->GetOutgoingChannel() == EChatMessageType::Whisper)
		{
			if (!ActiveTab->GetChatViewModel()->GetSelectedFriendViewModel().IsValid())
			{
				return EVisibility::Collapsed;
			}
		}
		return EVisibility::Visible;
	}

	virtual const FText GetOutgoingChannelText() const override
	{
		if (ActiveTab.IsValid())
		{
			return ActiveTab->GetOutgoingChannelText();
		}
		return FText::GetEmpty();
	}

	virtual EVisibility GetChatEntryVisibility() const override
	{
		return ChatDisplayService->GetEntryBarVisibility();
	}

	virtual EChatMessageType::Type GetOutgoingChannel() const override
	{
		if (ActiveTab.IsValid())
		{
			return ActiveTab->GetOutgoingChannel();
		}
		return EChatMessageType::Invalid;
	}

	virtual bool DisplayChatSettings() const override
	{
		return !NavigationService->IsInGame();
	}

	virtual void SetChatMinimized(bool bIsMinimized) override
	{
		ChatDisplayService->SetChatMinimized(bIsMinimized);

		if (!bIsMinimized)
		{
			if (ActiveTab.IsValid())
			{
				ActivateTab(ActiveTab.ToSharedRef());
				HasPendingMessage = false;
			}
		}
	}

	virtual bool IsMinimizeEnabled() const override
	{
		return ChatDisplayService->IsChatMinimizeEnabled();
	}

	virtual bool IsChatMinimized() const override
	{
		return ChatDisplayService->IsChatMinimized();
	}

	virtual TSharedRef<FChatEntryViewModel> GetChatEntryViewModel() override
	{
		return ChatEntryViewModel;
	}

	virtual TSharedRef<FChatTipViewModel> GetChatTipViewModel() const
	{
		return FChatTipViewModelFactory::Create(MarkupService);
	}

	virtual bool HasPendingMessages() const
	{
		return HasPendingMessage;
	}

	virtual FFriendsChatMarkupService::FChatTipAvailable& OnChatTipAvailable() override
	{
		return MarkupService->OnChatTipAvailable();
	}

	DECLARE_DERIVED_EVENT(FChatChromeViewModelImpl, FChatChromeViewModel::FActiveTabChangedEvent, FActiveTabChangedEvent)

	virtual FActiveTabChangedEvent& OnActiveTabChanged() { return ActiveTabChangedEvent; }

	DECLARE_DERIVED_EVENT(FChatChromeViewModelImpl, FChatChromeViewModel::FVisibleTabsChangedEvent, FVisibleTabsChangedEvent)

	virtual FVisibleTabsChangedEvent& OnVisibleTabsChanged() { return VisibleTabsChangedEvent; }

	DECLARE_DERIVED_EVENT(FChatChromeViewModelImpl, FChatChromeViewModel::FOnOpenSettingsEvent, FOnOpenSettingsEvent)

	virtual FOnOpenSettingsEvent& OnOpenSettings() { return OpenSettingsEvent; }

	DECLARE_DERIVED_EVENT(FChatChromeViewModelImpl, FChatChromeViewModel::FOnRegenerateChatEvent, FOnRegenerateChatEvent)

	virtual FOnRegenerateChatEvent& OnRegenerateChat() { return RegenerateChatEvent; }

	DECLARE_DERIVED_EVENT(FChatChromeViewModelImpl, FChatChromeViewModel::FPlayNotificationEvent, FPlayNotificationEvent)

	virtual FPlayNotificationEvent& OnPlayNotification() { return PlayNotificationEvent; }

private:
	void HandleViewChangedEvent(EChatMessageType::Type NewChannel)
	{
		if (ChatDisplayService->HideChatChrome())
		{
			ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(NewChannel);
		}
		else
		{
			EChatMessageType::Type SelectedTab = NewChannel;
			if (NewChannel == EChatMessageType::Game && GamePartyService->ShouldCombineGameChatIntoPartyTab())
			{
				SelectedTab = EChatMessageType::Party;
			}

			for (const auto& Tab : Tabs)
			{
				if (Tab->GetTabID() == SelectedTab)
				{
					if (!VisibleTabs.Contains(Tab))
					{
						OnVisibleTabsChanged().Broadcast();
					}
					ActivateTab(Tab);

					if (NewChannel == EChatMessageType::Game || NewChannel == EChatMessageType::Party)
					{
						ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(NewChannel);
					}

					break;
				}
			}
		}
	}

	void HandleGameChatChanged()
	{
		if (GamePartyService->IsInGameChat())
		{
			for (const auto& Tab : Tabs)
			{
				if (Tab->GetTabID() == EChatMessageType::Game)
				{
					if (!VisibleTabs.Contains(Tab))
					{
						ActivateTab(Tab);
						NavigationService->ChangeViewChannel(EChatMessageType::Game);
					}
					break;
				}
			}
		}
		else
		{
			if (ActiveTab.IsValid() && ActiveTab->GetTabID() == EChatMessageType::Game)
			{
				if (GamePartyService->IsInPartyChat())
				{
					NavigationService->ChangeViewChannel(EChatMessageType::Party);
				}
				else
				{
					NavigateToValidTab();
				}
			}
		}
	}

	void HandleTeamChatChanged(bool bEnabled)
	{
		MessageService->RemoveTeamMessages();
		MessageService->RemoveGameAdminMessages();

		for (const auto& Tab : Tabs)
		{
			if (Tab->GetTabID() == EChatMessageType::Team)
			{
				Tab->GetChatViewModel()->ClearMessages();
			}
		}

		if (ChatDisplayService->HideChatChrome())
		{
			if (ActiveTab.IsValid())
			{
				if (bEnabled)
				{
					ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
				}
				else
				{
					ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Whisper);
				}
			}
		}
		else
		{
			if (bEnabled)
			{
				NavigationService->ChangeViewChannel(EChatMessageType::Team);
			}
			else
			{
				NavigateToValidTab();
			}
		}
	}

	void HandlePartyMemberJoined(const FString& DisplayName)
	{
		FText JoinedMessage = FText::Format(LOCTEXT("JoinedMessage", "{0} joined the party."), FText::FromString(DisplayName));
		MessageService->InsertMessage(JoinedMessage, EChatMessageType::Party);
	}

	void HandlePartyMemberExited(const FString& DisplayName, const EMemberExitedReason Reason)
	{
		FText LeftMessage;
		if (Reason == EMemberExitedReason::Kicked)
		{
			LeftMessage = FText::Format(LOCTEXT("KickedMessage", "{0} was kicked from the party."), FText::FromString(DisplayName));
		}
		else if (Reason == EMemberExitedReason::Removed)
		{
			LeftMessage = FText::Format(LOCTEXT("RemovedMessage", "{0} was removed from the party."), FText::FromString(DisplayName));
		}
		else
		{
			LeftMessage = FText::Format(LOCTEXT("LeftMessage", "{0} left the party."), FText::FromString(DisplayName));
		}

		MessageService->InsertMessage(LeftMessage, EChatMessageType::Party);
	}

	void HandlePartyChatChanged()
	{
		if (ChatDisplayService->HideChatChrome())
		{
			if (ActiveTab.IsValid())
			{
				ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Party);
			}
		}
		else
		{
			if (GamePartyService->IsInPartyChat())
			{
				for (const auto& Tab : Tabs)
				{
					if (Tab->GetTabID() == EChatMessageType::Party)
					{
						if (!VisibleTabs.Contains(Tab))
						{
							ActivateTab(Tab);
							NavigationService->ChangeViewChannel(EChatMessageType::Party);
						}
						break;
					}
				}
			}
			else
			{
				if (ActiveTab.IsValid() && ActiveTab->GetTabID() == EChatMessageType::Party)
				{
					NavigateToValidTab();
				}
			}
		}
	}

	void NavigateToValidTab()
	{
		TSharedPtr<FChatChromeTabViewModel> TabToActivate;
		GetVisibleTabs();
		for (const auto& VisibleTab : VisibleTabs)
		{
			if (VisibleTab->GetTabID() == EChatMessageType::Global)
			{
				TabToActivate = VisibleTab;
				break;
			}
			else if (VisibleTab->GetTabID() == EChatMessageType::Whisper)
			{
				TabToActivate = VisibleTab;
			}
		}

		if (TabToActivate.IsValid())
		{
			ActivateTab(TabToActivate.ToSharedRef());
		}
		else if (WhisperTab.IsValid())
		{
			ActivateTab(WhisperTab.ToSharedRef());
		}
		else
		{
			NavigationService->ChangeViewChannel(EChatMessageType::Whisper);
		}
	}

	void HandleCycleTabs(bool bReverse)
	{
		if (ChatDisplayService->HideChatChrome())
		{
			if (bReverse)
			{
				DecrementInGameChatChannel();
			}
			else
			{
				IncrementInGameChatChannel();
			}
		}
		else
		{
			GetVisibleTabs();

			if (VisibleTabs.Num() > 1 || !ActiveTab.IsValid() || !ActiveTab->IsTabVisible())
			{
				bool SetNext = false;
				for (const auto& VisibleTab : VisibleTabs)
				{
					if (SetNext)
					{
						ActivateTab(VisibleTab, true);
						SetNext = false;
						break;
					}
					else if (VisibleTab == ActiveTab)
					{
						SetNext = true;
					}
				}

				if (VisibleTabs.Num() && (SetNext || !ActiveTab.IsValid()))
				{
					ActivateTab(VisibleTabs[0], true);
				}
			}
		}
	}

	void DecrementInGameChatChannel()
	{
		bool bAtStartOfList = MarkupService->IsAtStartOfFriendsList();

		EChatMessageType::Type CurrentMessageChannel = ActiveTab->GetOutgoingChannel();
		switch (CurrentMessageChannel)
		{
		case EChatMessageType::Whisper:
			{
				if (bAtStartOfList)
				{
					if (GamePartyService->IsInTeamChat())
					{
						ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
					}
					else if (GamePartyService->IsInPartyChat())
					{
						ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Party);
					}
					else
					{
						MarkupService->SetPreviousValidFriend();
					}
				}
				else
				{
					MarkupService->SetPreviousValidFriend();
				}
				return;
			}
		case EChatMessageType::Team:
			{
				if (GamePartyService->IsInPartyChat())
				{
					ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Party);
					return;
				}
			}
		}
		MarkupService->SetPreviousValidFriend();
		ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Whisper);
	}

	void IncrementInGameChatChannel()
	{
		bool bAtEndOfList = MarkupService->IsAtEndOfFriendsList();

		EChatMessageType::Type CurrentMessageChannel = ActiveTab->GetOutgoingChannel();
		switch (CurrentMessageChannel)
		{
		case EChatMessageType::Whisper:
			{
				if (bAtEndOfList)
				{
					if (GamePartyService->IsInPartyChat())
					{
						ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Party);
					}
					else if (GamePartyService->IsInTeamChat())
					{
						ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
					}
					else
					{
						MarkupService->SetNextValidFriend();
					}
				}
				else
				{
					MarkupService->SetNextValidFriend();
				}
				return;
			}
		case EChatMessageType::Party:
			{
				if (GamePartyService->IsInTeamChat())
				{
					ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
					return;
				}
			}
		}
		MarkupService->SetNextValidFriend();
		ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Whisper);
	}

	void HandleSetFocus(bool bShowMarkup)
	{
		if (ChatDisplayService->HideChatChrome() && ActiveTab.IsValid())
		{
			if (GamePartyService->IsInTeamChat() && MarkupService->GetValidatedInput().IsEmpty())
			{
				ActiveTab->GetChatViewModel()->SetOutgoingMessageChannel(EChatMessageType::Team);
			}
		}
	}

	void HandleMinimized()
	{
		MarkupService->OnChatTipAvailable().Broadcast(false);
	}

	void HandleRegenerateChatWindows()
	{
		OnRegenerateChat().Broadcast();
	}


	void HandleChatMessageReceived(TSharedRef<FFriendChatMessage> NewMessage)
	{
		if (!ChatDisplayService->HideChatChrome())
		{
			if (!ActiveTab.IsValid() || ActiveTab->GetChatViewModel()->IsChannelSet(NewMessage->MessageType) == false)
			{
				bool bRequestedNotificationAnimation = false;
				for (const auto& Tab : Tabs)
				{
					if (Tab->GetChatViewModel()->GetDefaultChannelType() == NewMessage->MessageType)
					{
						Tab->SetPendingMessage();
						OnPlayNotification().Broadcast(Tab->GetTabID());
						bRequestedNotificationAnimation = true;
						break;
					}
				}

				if (ChatDisplayService->IsChatMinimized())
				{
					HasPendingMessage = true;
					if (!bRequestedNotificationAnimation)
					{
						OnPlayNotification().Broadcast(NewMessage->MessageType);
					}
				}
			}
		}

		if (NewMessage->MessageType == EChatMessageType::Whisper)
		{
			if (!NewMessage->bIsFromSelf)
			{
				MarkupService->SetLastMessageFriend(NewMessage->SenderId);
			}
		}
	}

	void Initialize()
	{
		NavigationService->OnChatViewChanged().AddSP(this, &FChatChromeViewModelImpl::HandleViewChangedEvent);
		NavigationService->OnCycleChatTabEvent().AddSP(this, &FChatChromeViewModelImpl::HandleCycleTabs);
		GamePartyService->OnPartyChatChanged().AddSP(this, &FChatChromeViewModelImpl::HandlePartyChatChanged);
		GamePartyService->OnPartyMemberJoined().AddSP(this, &FChatChromeViewModelImpl::HandlePartyMemberJoined);
		GamePartyService->OnPartyMemberExited().AddSP(this, &FChatChromeViewModelImpl::HandlePartyMemberExited);
		MessageService->OnChatMessageAdded().AddSP(this, &FChatChromeViewModelImpl::HandleChatMessageReceived);

		if (!ChatDisplayService->HideChatChrome())
		{
			GamePartyService->OnGameChatChanged().AddSP(this, &FChatChromeViewModelImpl::HandleGameChatChanged);
		}
		GamePartyService->OnTeamChatChanged().AddSP(this, &FChatChromeViewModelImpl::HandleTeamChatChanged);
		ChatDisplayService->OnChatListSetFocus().AddSP(this, &FChatChromeViewModelImpl::HandleSetFocus);
		ChatDisplayService->OnChatMinimized().AddSP(this, &FChatChromeViewModelImpl::HandleMinimized);
		ChatDisplayService->OnRegenerateChatWindows().AddSP(this, &FChatChromeViewModelImpl::HandleRegenerateChatWindows);
	}

	FChatChromeViewModelImpl(
		const TSharedRef<FFriendsNavigationService>& InNavigationService,
		const TSharedRef<FGameAndPartyService>& InGamePartyService,
		const TSharedRef<FChatDisplayService>& InChatDisplayService,
		const TSharedRef<IChatSettingsService>& InChatSettingsService,
		const TSharedRef<FChatEntryViewModel>& InChatEntryViewModel,
		const TSharedRef<FFriendsChatMarkupService>& InMarkupService,
		const TSharedRef<FMessageService>& InMessageService)
		: NavigationService(InNavigationService)
		, GamePartyService(InGamePartyService)
		, ChatDisplayService(InChatDisplayService)
		, ChatSettingsService(InChatSettingsService)
		, ChatEntryViewModel(InChatEntryViewModel)
		, MarkupService(InMarkupService)
		, MessageService(InMessageService)
		, HasPendingMessage(false)
		, RegenerateChat(false) {};

private:
	FActiveTabChangedEvent ActiveTabChangedEvent;
	FVisibleTabsChangedEvent VisibleTabsChangedEvent;
	FOnOpenSettingsEvent OpenSettingsEvent;
	FOnRegenerateChatEvent RegenerateChatEvent;
	FPlayNotificationEvent PlayNotificationEvent;

	TSharedPtr<FChatChromeTabViewModel> ActiveTab;
	TSharedPtr<FChatChromeTabViewModel> WhisperTab;
	TArray<TSharedRef<FChatChromeTabViewModel>> Tabs;
	TArray<TSharedRef<FChatChromeTabViewModel>> VisibleTabs;
	TSharedRef<FFriendsNavigationService> NavigationService;
	TSharedRef<FGameAndPartyService> GamePartyService;
	TSharedRef<FChatDisplayService> ChatDisplayService;
	TSharedRef<IChatSettingsService> ChatSettingsService;
	TSharedPtr<FChatSettingsViewModel> ChatSettingsViewModel;
	TSharedRef<FChatEntryViewModel> ChatEntryViewModel;
	TSharedRef<FFriendsChatMarkupService> MarkupService;
	TSharedRef<FMessageService> MessageService;
	bool HasPendingMessage;
	bool RegenerateChat;

	friend FChatChromeViewModelFactory;
};

TSharedRef<FChatChromeViewModel> FChatChromeViewModelFactory::Create(
	const TSharedRef<FFriendsNavigationService>& NavigationService,
	const TSharedRef<FGameAndPartyService>& GamePartyService,
	const TSharedRef<FChatDisplayService>& ChatDisplayService,
	const TSharedRef<IChatSettingsService>& InChatSettingsService,
	const TSharedRef<FChatEntryViewModel>& InChatEntryViewModel,
	const TSharedRef<FFriendsChatMarkupService>& InMarkupService,
	const TSharedRef<FMessageService>& InMessageService
)
{
	TSharedRef<FChatChromeViewModelImpl> ViewModel(new FChatChromeViewModelImpl(NavigationService, GamePartyService, ChatDisplayService, InChatSettingsService, InChatEntryViewModel, InMarkupService, InMessageService));
	ViewModel->Initialize();
	return ViewModel;
}

#undef LOCTEXT_NAMESPACE
