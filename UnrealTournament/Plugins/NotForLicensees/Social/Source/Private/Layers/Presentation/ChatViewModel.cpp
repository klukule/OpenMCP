// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsFontStyleService.h"
#include "ChatItemViewModel.h"
#include "ChatViewModel.h"
#include "FriendViewModel.h"
#include "OnlineChatInterface.h"
#include "FriendsNavigationService.h"
#include "FriendsService.h"
#include "ChatTipViewModel.h"
#include "ChatSettingsService.h"
#include "GameAndPartyService.h"
#include "FriendsAndChatAnalytics.h"
#include "FriendRecentPlayerItems.h"
#include "ChatDisplayService.h"
#include "ChatTextLayoutMarshaller.h"
#include "ChatTextLayout.h"

#define LOCTEXT_NAMESPACE ""

#define UE_LOG_SOCIALCHAT(Verbosity, Format, ...) \
{ \
	UE_LOG(LogSocialChat, Verbosity, TEXT("%s"), *FString::Printf(Format, ##__VA_ARGS__)); \
}

class FChatViewModelImpl
	: public FChatViewModel
{
public:
	virtual void Initialize(bool bBindNavService) override
	{
		if (bBindNavService)
		{
			NavigationService->OnChatFriendSelected().AddSP(this, &FChatViewModelImpl::HandleChatFriendSelected);
		}
		MessageService->OnChatMessageAdded().AddSP(this, &FChatViewModelImpl::HandleMessageAdded);
		ChatDisplayService->OnChatMessageCommitted().AddSP(this, &FChatViewModelImpl::HandleScrollToEnd);
		ChatDisplayService->OnChatMinimized().AddSP(this, &FChatViewModelImpl::HandleScrollToEnd);
		NavigationService->OnPageKeyEvent().AddSP(this, &FChatViewModelImpl::HandlePageKeyEvent);
		FriendsService->OnFriendsListUpdated().AddSP(this, &FChatViewModelImpl::HandleFriendsListUpdated);
		bAllowFade = ChatSettingsService->GetFlagOption(EChatSettingsType::NeverFadeMessages);
		WindowOpacity = ChatSettingsService->GetSliderValue(EChatSettingsType::WindowOpacity);
		ChatSettingsService->OnChatSettingStateUpdated().AddSP(this, &FChatViewModelImpl::HandleSettingsChanged);
		ChatSettingsService->OnChatSettingValueUpdated().AddSP(this, &FChatViewModelImpl::HandleValueSettingsChanged);

		RefreshMessages();
	}

	virtual FText GetChatGroupText(bool ShowWhisperFriendsName) const override
	{
		if (OutgoingMessageChannel == EChatMessageType::Whisper)
		{
			return SelectedFriend.IsValid() && ShowWhisperFriendsName ? SelectedFriend->DisplayName : EChatMessageType::ToText(OutgoingMessageChannel);
		}
		return EChatMessageType::ToText(OutgoingMessageChannel);
	}

	virtual TArray<TSharedRef<FChatItemViewModel>>& GetMessages() override
	{
		return FilteredMessages;
	}

	virtual int32 GetMessageCount() const override
	{
		return FilteredMessages.Num();
	}

	virtual bool HasDefaultChannelMessage() const override
	{
		for (const auto& Message : FilteredMessages)
		{
			if (Message->GetMessageType() == GetDefaultChannelType())
			{
				return true;
			}
		}
		return false;
	}

	virtual void ClearMessages() override
	{
		ClearMessagesEvent.Broadcast();
	}

	virtual TSharedPtr<FFriendViewModel> GetFriendViewModel(const TSharedPtr<const FUniqueNetId> InUserID, const FText Username) override
	{
		TSharedPtr<IFriendItem> FoundFriend = FriendsService->FindUser(InUserID.ToSharedRef());

		if (!FoundFriend.IsValid())
		{
			FoundFriend = FriendsService->FindBlockedPlayer(*InUserID.Get());
		}
		if (!FoundFriend.IsValid())
		{
			FoundFriend = FriendsService->FindRecentPlayer(*InUserID.Get());
		}
		if (!FoundFriend.IsValid())
		{
			FoundFriend = MakeShareable(new FFriendRecentPlayerItem(InUserID, Username));
		}
		if (FoundFriend.IsValid())
		{
			return FriendViewModelFactory->Create(FoundFriend.ToSharedRef());
		}
		return nullptr;
	}

	virtual TSharedPtr<FFriendViewModel> GetFriendViewModel(const FString InUserID, const FText Username) override
	{
		TSharedPtr<const FUniqueNetId> NetID = FriendsService->CreateUniquePlayerId(InUserID);
		return GetFriendViewModel(NetID, Username);
	}

	virtual void SetDefaultOutgoingChannel(EChatMessageType::Type InChannel)
	{
		DefaultChannel = InChannel;
		SetOutgoingMessageChannel(DefaultChannel);
	}

	virtual void SetDefaultChannelFlags(uint16 ChatFlags) override
	{
		DefaultChatChannelFlags = ChatFlags;
		SetChannelFlags(DefaultChatChannelFlags);
	}

	virtual void ResetToDefaultChannel() override
	{
		SetChannelFlags(DefaultChatChannelFlags);
		SetOutgoingMessageChannel(DefaultChannel);
	}

	virtual void SetChannelFlags(uint16 ChatFlags) override
	{
		ChatChannelFlags = ChatFlags;
		bHasActionPending = false;
		if (!IsChannelSet(EChatMessageType::Whisper))
		{
			SelectedFriend.Reset();
		}
	}

	virtual uint16 GetChannelFlags() override
	{
		return ChatChannelFlags;
	}

	virtual bool IsChannelSet(const EChatMessageType::Type InChannel) override
	{
		return (InChannel & ChatChannelFlags) != 0;
	}

	virtual void ToggleChannel(const EChatMessageType::Type InChannel) override
	{
		ChatChannelFlags ^= InChannel;
	}

	virtual void SetOutgoingMessageChannel(const EChatMessageType::Type InChannel) override
	{
		UE_LOG_SOCIALCHAT(Verbose, TEXT("Changing outgoing message channel to %s"), *EChatMessageType::ToText(InChannel).ToString());
		OutgoingMessageChannel = InChannel;
		if (InChannel == EChatMessageType::Whisper && IsWhisperFriendSet())
		{
			OutGoingChannelText = FText::Format(LOCTEXT("WhisperChannelText", "{0} {1}"), EChatMessageType::ToText(OutgoingMessageChannel), SelectedFriend->DisplayName);
		}
		else if (DefaultChannel == EChatMessageType::Combined)
		{
			OutGoingChannelText = EChatMessageType::ToText(OutgoingMessageChannel);
		}
	}

	virtual void NavigateToChannel(const EChatMessageType::Type InChannel) override
	{
		UE_LOG_SOCIALCHAT(Verbose, TEXT("Changing view channel to %s"), *EChatMessageType::ToText(InChannel).ToString());
		if (InChannel == EChatMessageType::Party || InChannel == EChatMessageType::Game)
		{
			if (GamePartyService->IsInGameChat() || GamePartyService->IsInPartyChat())
			{
				NavigationService->ChangeViewChannel(InChannel);
			}
		}
		else
		{
			NavigationService->ChangeViewChannel(InChannel);
		}
	}

	virtual EChatMessageType::Type GetOutgoingChatChannel() const override
	{
		return OutgoingMessageChannel;
	}

	virtual FText GetOutgoingChannelText() const override
	{
		return OutGoingChannelText;
	}

	virtual FText GetChannelErrorText() const override
	{
		if (OutgoingMessageChannel == EChatMessageType::Whisper && !IsWhisperFriendSet())
		{
			return NSLOCTEXT("ChatViewModel", "NoFriendSet", "No Friend Set.");
		}
		return FText::GetEmpty();
	}

	virtual void SetWhisperFriend(const TSharedPtr<FSelectedFriend> InFriend) override
	{
		SelectedFriend = InFriend;
		if (SelectedFriend->UserID.IsValid())
		{
			SelectedFriend->ViewModel = GetFriendViewModel(SelectedFriend->UserID, SelectedFriend->DisplayName);
		}
		SelectedFriend->MessageType = EChatMessageType::Whisper;
		bHasActionPending = false;

		if (OutgoingMessageChannel == EChatMessageType::Whisper || GetChatChannelType() == EChatMessageType::Combined)
		{
			SetOutgoingMessageChannel(EChatMessageType::Whisper);
		}
	}

	virtual bool IsWhisperFriendSet() const override
	{
		return SelectedFriend.IsValid();
	}

	virtual TSharedPtr<FFriendViewModel> GetSelectedFriendViewModel() const override
	{
		if (SelectedFriend.IsValid() && SelectedFriend->UserID.IsValid())
		{
			return SelectedFriend->ViewModel;
		}
		return nullptr;
	}

	virtual bool IsInPartyChat() const override
	{
		return GamePartyService->IsInPartyChat();
	}

	virtual bool IsInTeamChat() const override
	{
		return GamePartyService->IsInTeamChat();
	}

	virtual bool IsInGameChat() const override
	{
		return GamePartyService->IsInGameChat();
	}

	virtual bool IsLiveStreaming() const override
	{
		return GamePartyService->IsLiveStreaming();
	}

	virtual EChatMessageType::Type GetChatChannelType() const override
	{
		if ((ChatChannelFlags ^ EChatMessageType::Global) == 0)
		{
			return EChatMessageType::Global;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Whisper) == 0)
		{
			return EChatMessageType::Whisper;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Party) == 0)
		{
			return EChatMessageType::Party;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Game) == 0)
		{
			return EChatMessageType::Game;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Team) == 0)
		{
			return EChatMessageType::Team;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Combined) == 0)
		{
			return EChatMessageType::Combined;
		}
		if ((ChatChannelFlags ^ EChatMessageType::Empty) == 0)
		{
			return EChatMessageType::Empty;
		}
		return EChatMessageType::Custom;
	}

	virtual EChatMessageType::Type GetDefaultChannelType() const override
	{
		return DefaultChannel;
	}

	virtual bool DisplayChatOption(TSharedRef<FFriendViewModel> FriendViewModel) override
	{
		return GetOutgoingChatChannel() != EChatMessageType::Whisper || !SelectedFriend.IsValid() || !SelectedFriend->ViewModel.IsValid() || SelectedFriend->ViewModel->GetFriendItem() != FriendViewModel->GetFriendItem();
	}

	virtual bool IsOverrideDisplaySet() override
	{
		return OverrideDisplayVisibility;
	}

	virtual bool IsGlobalEnabled() override
	{
		return !ChatDisplayService->HideChatChrome();
	}

	virtual bool IsInGameUI() override
	{
		return ChatDisplayService->HideChatChrome();
	}

	void SetWhisperFriend(const FText Username, TSharedPtr<const FUniqueNetId> UniqueID)
	{
		TSharedPtr<FSelectedFriend> NewFriend = FindFriend(UniqueID);
		if (!NewFriend.IsValid())
		{
			NewFriend = MakeShareable(new FSelectedFriend());
			NewFriend->DisplayName = Username;
			NewFriend->UserID = UniqueID;
			SetWhisperFriend(NewFriend);
		}
	}

	const TSharedPtr<FSelectedFriend> GetWhisperFriend() const
	{
		return SelectedFriend;
	}

protected:
	virtual bool FilterMessage(const TSharedRef<FFriendChatMessage>& Message)
	{
		bool Changed = false;

		if (GetDefaultChannelType() == EChatMessageType::Whisper && Message->MessageType == EChatMessageType::Whisper && !SelectedFriend.IsValid())
		{
			if (Message->bIsFromSelf)
			{
				SetWhisperFriend(Message->ToName, Message->RecipientId);
			}
			else
			{
				SetWhisperFriend(Message->FromName, Message->SenderId);
			}
		}

		if (Message->bIsFromSelf && IsActive())
		{
			AggregateMessage(Message);
			Changed = true;
		}
		else if (IsChannelSet(Message->MessageType))
		{
			AggregateMessage(Message);
			Changed = true;
		}
		return Changed;
	}

	void AggregateMessage(const TSharedRef<FFriendChatMessage>& Message)
	{
		FilteredMessages.Add(FChatItemViewModelFactory::Create(Message));
	}

	void RefreshMessages() override
	{
		const TArray<TSharedRef<FFriendChatMessage>>& Messages = MessageService->GetMessages();
		FilteredMessages.Empty();

		bool AddedItem = false;
		for (const auto& Message : Messages)
		{
			AddedItem |= FilterMessage(Message);
		}

		if (AddedItem)
		{
			OnChatListUpdated().Broadcast();
		}
	}

private:
	TSharedPtr<FSelectedFriend> FindFriend(TSharedPtr<const FUniqueNetId> UniqueID)
	{
		for (const auto& ExistingFriend : RecentPlayerList)
		{
			if (ExistingFriend->UserID == UniqueID)
			{
				return ExistingFriend;
			}
		}
		return nullptr;
	}

	void HandleMessageAdded(const TSharedRef<FFriendChatMessage> NewMessage)
	{
		if (FilterMessage(NewMessage))
		{
			OnChatListUpdated().Broadcast();
		}
	}

	void HandleScrollToEnd()
	{
		OnScrollToEnd().Broadcast();
	}

	void HandlePageKeyEvent(bool bScrollUp)
	{
		OnPageKeyEvent().Broadcast(bScrollUp);
	}

	void HandleFriendsListUpdated()
	{
		if (SelectedFriend.IsValid())
		{
			if (!FriendsService->FindUser(*SelectedFriend->UserID).IsValid())
			{
				SelectedFriend->ViewModel.Reset();
			}
		}
	}

	void HandleChatFriendSelected(TSharedRef<IFriendItem> ChatFriend, bool bSetFocus)
	{
		if (GetOutgoingChatChannel() == EChatMessageType::Whisper)
		{
			SetWhisperFriend(FText::FromString(ChatFriend->GetName()), ChatFriend->GetUniqueID());
			OnChatListUpdated().Broadcast();
			if (bSetFocus)
			{
				ChatDisplayService->SetFocus();
			}
		}
	}

public:
	virtual void SetCaptureFocus(bool bInCaptureFocus) override
	{
		bCaptureFocus = bInCaptureFocus;
	}

	virtual void SetCurve(FCurveHandle InFadeCurve) override
	{
		FadeCurve = InFadeCurve;
	}

	virtual bool ShouldCaptureFocus() const override
	{
		return bCaptureFocus;
	}

	virtual float GetTimeTransparency() const override
	{
		return FadeCurve.GetLerp();
	}

	virtual bool IsFadeBackgroundEnabled() const override
	{
		return ChatDisplayService->IsFadeBackgroundEnabled();
	}

	virtual EVisibility GetChatListVisibility() const override
	{
		return ChatDisplayService->GetChatListVisibility();
	}

	virtual EVisibility GetChatMaximizeVisibility() const override
	{
		return ChatDisplayService->IsChatMinimizeEnabled() && ChatDisplayService->IsChatMinimized() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	virtual bool IsChatMinimized() const override
	{
		return ChatDisplayService->IsChatMinimized();
	}

	virtual void SetIsActive(bool InIsActive)
	{
		bIsActive = InIsActive;
		OverrideDisplayVisibility = true;

		if (bIsActive)
		{
			if (GetDefaultChannelType() == EChatMessageType::Party)
			{
				if (GamePartyService->IsInGameChat())
				{
					SetOutgoingMessageChannel(EChatMessageType::Game);
				}
				else if (GamePartyService->IsInPartyChat())
				{
					SetOutgoingMessageChannel(EChatMessageType::Party);
				}
			}
			else if (GetDefaultChannelType() == EChatMessageType::Combined)
			{
				SetOutgoingMessageChannel(EChatMessageType::Whisper);
			}
			else
			{
				SetOutgoingMessageChannel(GetDefaultChannelType());
			}
			ChatDisplayService->SetActiveTab(SharedThis(this));

			OnScrollToEnd().Broadcast();
		}
	}

	virtual bool MultiChat() override
	{
		return true;
	}

	virtual void SetInteracted() override
	{
		ChatDisplayService->ChatEntered();
	}

	virtual void ChatWindowActivated() override
	{
		if (ChatDisplayService->IsWindowed())
		{
			ChatDisplayService->SetFocus();
		}
	}

	virtual float GetWindowOpacity() override
	{
		return WindowOpacity;
	}

	virtual bool IsActive() const override
	{
		return bIsActive;
	}

	virtual void HandleSettingsChanged(EChatSettingsType::Type OptionType, bool NewState)
	{
		if (OptionType == EChatSettingsType::NeverFadeMessages)
		{
			bAllowFade = !NewState;
		}

		if (OptionType == EChatSettingsType::ShowTimeStamps)
		{
			OnSettingsChangedEvent().Broadcast();
		}
	}

	virtual void HandleValueSettingsChanged(EChatSettingsType::Type OptionType, float Value)
	{
		if (OptionType == EChatSettingsType::WindowOpacity)
		{
			WindowOpacity = Value;
		}
	}

	virtual TSharedPtr<class FChatTextLayoutMarshaller> GetRichTextMarshaller(const FSocialStyle* Style, const TSharedPtr<FFriendsFontStyleService>& FontService) override
	{
		bool bShowTimeStamp = ChatSettingsService->GetFlagOption(EChatSettingsType::ShowTimeStamps) == true;
		FVector2D TimestampMeasure;
		if (bShowTimeStamp)
		{
			TimestampMeasure = GetTimeStampMeasure(FontService);
		}

		TSharedRef<FChatTextLayoutMarshaller> Marshaller = FChatTextLayoutMarshallerFactory::Create(Style, FontService, MultiChat(), bShowTimeStamp, TimestampMeasure, ChatDisplayService, DefaultChannel);

		for (auto& Decorator : CustomDecorators)
		{
			Marshaller->AddCustomDecorator(Decorator);
		}

		return Marshaller;
	}

	virtual void SetCustomDecorators(const TArray<FSocialDecoratorData>& Decorators)
	{
		CustomDecorators = Decorators;
	}

	virtual TSharedRef<FSlateTextLayout> GetCustomLayout(FTextBlockStyle DefaultTextStyle, const TSharedRef<SWidget>& OwningWidget, const TSharedRef<FChatTextLayoutMarshaller>& InMarshaller)
	{
		return FChatTextLayout::Create(DefaultTextStyle, OwningWidget, ChatDisplayService, InMarshaller);
	}

	virtual FVector2D GetTimeStampMeasure(const TSharedPtr<class FFriendsFontStyleService>& FontService) const override
	{
		const float FontScale = 1.0f;
		TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

		FDateTime TestDatetime = FDateTime(2000, 1, 1, 12, 55, 55, 55);
		const FString TimeString = TEXT("[") + FText::AsTime(TestDatetime, EDateTimeStyle::Short, "GMT").ToString() + ("]");

		FShapedGlyphSequenceRef ShapedTimeString = FSlateApplication::Get().GetRenderer()->GetFontCache()->ShapeBidirectionalText(TimeString, FontService->GetSmallFont(), FontScale, TextBiDi::ETextDirection::LeftToRight, ETextShapingMethod::Auto);
		return FVector2D(ShapedTimeString->GetMeasuredWidth(), ShapedTimeString->GetMaxTextHeight());
	}

	virtual bool ShowTimeStamp() const override
	{
		return ChatSettingsService->GetFlagOption(EChatSettingsType::ShowTimeStamps) == true;
	}

	DECLARE_DERIVED_EVENT(FChatViewModelImpl, FChatViewModel::FChatListUpdated, FChatListUpdated)

	virtual FChatListUpdated& OnChatListUpdated() override
	{
		return ChatListUpdatedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatViewModelImpl, FChatViewModel::FScrollToEnd, FScrollToEnd)

	virtual FScrollToEnd& OnScrollToEnd() override
	{
		return ScrollToEndEvent;
	}

	DECLARE_DERIVED_EVENT(FChatViewModelImpl, FChatViewModel::FPageKeyEvent, FPageKeyEvent)

	virtual FPageKeyEvent& OnPageKeyEvent() override
	{
		return PageKeyEvent;
	}

	DECLARE_DERIVED_EVENT(FChatViewModelImpl, FChatViewModel::FClearMessagesEvent, FClearMessagesEvent)

	virtual FClearMessagesEvent& OnClearMessagesEvent() override
	{
		return ClearMessagesEvent;
	}

	DECLARE_DERIVED_EVENT(FChatViewModelImpl, FChatViewModel::FSettingChangedEvent, FSettingChangedEvent)

	virtual FSettingChangedEvent& OnSettingsChangedEvent() override
	{
		return SettingChangedEvent;
	}

private:
	void HandleChatLisUpdated()
	{
		OnChatListUpdated().Broadcast();
	}

	void SetFilteredMessages(TArray<TSharedRef<FChatItemViewModel>> InFilteredMessages)
	{
		FilteredMessages = InFilteredMessages;
	}

protected:
	FChatViewModelImpl(
		const TSharedRef<IFriendViewModelFactory>& InFriendViewModelFactory,
		const TSharedRef<FMessageService>& InMessageService,
		const TSharedRef<FFriendsNavigationService>& InNavigationService,
		const TSharedRef<FChatDisplayService>& InChatDisplayService,
		const TSharedRef<FFriendsService>& InFriendsService,
		const TSharedRef<FGameAndPartyService>& InGamePartyService,
		const TSharedRef<FChatSettingsService>& InSettingsService)
		: ChatChannelFlags(0)
		, DefaultChannel(EChatMessageType::Custom)
		, DefaultChatChannelFlags(0)
		, OutgoingMessageChannel(EChatMessageType::Custom)
		, FriendViewModelFactory(InFriendViewModelFactory)
		, MessageService(InMessageService)
		, NavigationService(InNavigationService)
		, ChatDisplayService(InChatDisplayService)
		, FriendsService(InFriendsService)
		, GamePartyService(InGamePartyService)
		, ChatSettingsService(InSettingsService)
		, bIsActive(false)
		, bInGame(true)
		, bInParty(false)
		, bHasActionPending(false)
		, bAllowJoinGame(false)
		, OverrideDisplayVisibility(false)
		, bAllowFade(true)
		, bUseOverrideColor(false)
		, bAllowGlobalChat(true)
		, bCaptureFocus(false)
		, bDisplayChatTip(false)
		, WindowOpacity(1.0f) {}

protected:
	uint16 ChatChannelFlags;

	EChatMessageType::Type DefaultChannel;
	uint16 DefaultChatChannelFlags;

	EChatMessageType::Type OutgoingMessageChannel;

	TSharedRef<IFriendViewModelFactory> FriendViewModelFactory;
	TSharedRef<FMessageService> MessageService;
	TSharedRef<FFriendsNavigationService> NavigationService;
	TSharedRef<FChatDisplayService> ChatDisplayService;
	TSharedRef<FFriendsService> FriendsService;
	TSharedRef<FGameAndPartyService> GamePartyService;
	TSharedRef<IChatSettingsService> ChatSettingsService;

	bool bIsActive;
	bool bInGame;
	bool bInParty;
	bool bHasActionPending;
	bool bAllowJoinGame;
	bool OverrideDisplayVisibility;

	TArray<TSharedRef<FChatItemViewModel>> FilteredMessages;
	TArray<TSharedPtr<FSelectedFriend>> RecentPlayerList;
	TSharedPtr<FSelectedFriend> SelectedFriend;
	TArray<FSocialDecoratorData> CustomDecorators;

	bool bAllowFade;
	bool bUseOverrideColor;
	bool bAllowGlobalChat;
	bool bCaptureFocus;
	bool bDisplayChatTip;
	float WindowOpacity;

	FText OutGoingChannelText;
	FCurveHandle FadeCurve;
	FChatListUpdated ChatListUpdatedEvent;
	FScrollToEnd ScrollToEndEvent;
	FPageKeyEvent PageKeyEvent;
	FClearMessagesEvent ClearMessagesEvent;
	FSettingChangedEvent SettingChangedEvent;

	EVisibility ChatEntryVisibility;
	FSlateColor OverrideColor;

private:
	friend FChatViewModelFactory;
};


class FWindowedChatViewModelImpl : public FChatViewModelImpl
{
private:
	FWindowedChatViewModelImpl(
		const TSharedRef<IFriendViewModelFactory>& FriendViewModelFactory,
		const TSharedRef<FMessageService>& MessageService,
		const TSharedRef<FFriendsNavigationService>& NavigationService,
		const TSharedRef<FChatDisplayService>& ChatDisplayService,
		const TSharedRef<FFriendsService>& FriendsService,
		const TSharedRef<FGameAndPartyService>& GamePartyService,
		const TSharedRef<FChatSettingsService>& SettingsService)
		: FChatViewModelImpl(FriendViewModelFactory, MessageService, NavigationService, ChatDisplayService, FriendsService, GamePartyService, SettingsService) {}

	virtual bool FilterMessage(const TSharedRef<FFriendChatMessage>& Message) override
	{
		const TSharedPtr<FSelectedFriend> WhisperFriend = GetWhisperFriend();
		bool Changed = false;

		if (ChatDisplayService->IsWindowed())
		{
			if (Message->MessageType == GetChatChannelType())
			{
				if (GetChatChannelType() == EChatMessageType::Whisper)
				{
					if (WhisperFriend.IsValid() && ((Message->bIsFromSelf && Message->RecipientId == WhisperFriend->UserID) || Message->SenderId == WhisperFriend->UserID))
					{
						AggregateMessage(Message);
						Changed = true;
					}
				}
				else
				{
					AggregateMessage(Message);
					Changed = true;
				}
			}
		}
		else
		{
			if (Message->bIsFromSelf)
			{
				AggregateMessage(Message);
				Changed = true;
			}
			else if (GetChatChannelType() == EChatMessageType::Whisper && WhisperFriend.IsValid())
			{
				if ((Message->bIsFromSelf && Message->RecipientId == WhisperFriend->UserID) || Message->SenderId == WhisperFriend->UserID)
				{
					AggregateMessage(Message);
					Changed = true;
				}
			}
			else
			{
				if (IsChannelSet(Message->MessageType))
				{
					AggregateMessage(Message);
					Changed = true;
				}
			}
		}
		return Changed;
	}

	virtual bool MultiChat() override
	{
		return false;
	}

	friend FChatViewModelFactory;
};

TSharedRef<FChatViewModel> FChatViewModelFactory::Create(
	const TSharedRef<IFriendViewModelFactory>& FriendViewModelFactory,
	const TSharedRef<FMessageService>& MessageService,
	const TSharedRef<FFriendsNavigationService>& NavigationService,
	const TSharedRef<FChatDisplayService>& ChatDisplayService,
	const TSharedRef<FFriendsService>& FriendsService,
	const TSharedRef<FGameAndPartyService>& GamePartyService,
	const TSharedRef<FChatSettingsService>& SettingsService,
	EChatViewModelType::Type ChatType)
{
	if (ChatType == EChatViewModelType::Windowed)
	{
		TSharedRef<FWindowedChatViewModelImpl> ViewModel(new FWindowedChatViewModelImpl(FriendViewModelFactory, MessageService, NavigationService, ChatDisplayService, FriendsService, GamePartyService, SettingsService));
		return ViewModel;
	}
	TSharedRef<FChatViewModelImpl> ViewModel(new FChatViewModelImpl(FriendViewModelFactory, MessageService, NavigationService, ChatDisplayService, FriendsService, GamePartyService, SettingsService));
	return ViewModel;
}

#undef LOCTEXT_NAMESPACE
