// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatDisplayService.h"
#include "ChatViewModel.h"
#include "ChatTextLayoutMarshaller.h"

class FChatDisplayServiceImpl
	: public FChatDisplayService
{
public:
	~FChatDisplayServiceImpl()
	{
		if (TickerHandle.IsValid())
		{
			FTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		}
	}

	virtual void SetMinimizeEnabled(bool InMinimizeEnabled) override
	{
		ChatMinimizeEnabled = InMinimizeEnabled;
	}

	virtual void SetListFadeTime(float InListFadeTime) override
	{
		ChatFadeInterval = InListFadeTime;
	}

	virtual void SetMaxChatLength(int32 InMaxChatLength) override
	{
		MaxChatLength = InMaxChatLength;
	}

	virtual void SetMinimizedChatMessageNum(int32 InMinimizedChatMessageNum) override
	{
		MinimizedChatMessageNum = InMinimizedChatMessageNum;
	}

	virtual void SetHideChrome(bool bInHideChrome) override
	{
		bHideChrome = bInHideChrome;
		if (bHideChrome)
		{
			ChatEntryVisibility = EVisibility::Hidden;
			RequestFadeChat();
		}
	}

	virtual void SetChatOrientation(EChatOrientationType::Type InChatOrientation) override
	{
		ChatOrientation = InChatOrientation;
	}

	virtual EChatOrientationType::Type GetChatOrientation() override
	{
		return ChatOrientation;
	}

	virtual void SetFocus(bool bShowMarkup = false) override
	{
		SetChatEntryVisibility(true);
		ChatMinimized = false;
		ChatAutoFaded = false;
		OnChatListSetFocus().Broadcast(bShowMarkup);
	}

	virtual void ChatEntered() override
	{
		SetChatEntryVisibility(true);
	}

	virtual void ChatLostFocus() override
	{
		if (bHideChrome)
		{
			SetChatEntryVisibility(false);
		}
		else if (AutoReleaseFocus)
		{
			OnFocuseReleasedEvent().Broadcast();
		}
	}

	virtual void MessageCommitted(bool bSkipClearFocus) override
	{
		OnChatMessageCommitted().Broadcast();
		OnClearChatEntry().Broadcast();

		if (bHideChrome)
		{
			SetChatEntryVisibility(false);
		}

		if (IsChatMinimized())
		{
			ChatListVisibility = EVisibility::HitTestInvisible;
		}

		if (AutoReleaseFocus && !bSkipClearFocus)
		{
			ChatLostFocus();
		}
	}

	virtual void EmptyMessageCommitted() override
	{
		if (bHideChrome)
		{
			SetChatEntryVisibility(false);
		}
		OnClearChatEntry().Broadcast();
		OnFocuseReleasedEvent().Broadcast();
	}

	virtual EVisibility GetEntryBarVisibility() const override
	{
		if (EntryVisibilityOverride.IsSet())
		{
			return EntryVisibilityOverride.GetValue();
		}
		return ChatEntryVisibility;
	}

	virtual EVisibility GetChatHeaderVisibiliy() const override
	{
		if (TabVisibilityOverride.IsSet())
		{
			return TabVisibilityOverride.GetValue();
		}

		return IsChatMinimized() ? EVisibility::Collapsed : ChatEntryVisibility;
	}

	virtual EVisibility GetChatWindowVisibiliy() const override
	{
		return IsChatMinimized() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
	}

	virtual EVisibility GetChatMinimizedVisibility() const override
	{
		return IsChatMinimized() ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed;
	}

	virtual EVisibility GetChatListVisibility() const override
	{
		if (ChatListVisibilityOverride.IsSet())
		{
			return ChatListVisibilityOverride.GetValue();
		}
		return ChatListVisibility;
	}

	virtual int32 GetMinimizedChatMessageNum() const override
	{
		return MinimizedChatMessageNum;
	}

	virtual void SetFadeBackgroundEnabled(bool bEnabled) override
	{
		FadeBackgroundEnabled = bEnabled;
	}

	virtual bool IsFadeBackgroundEnabled() const override
	{
		return FadeBackgroundEnabled;
	}

	virtual EVisibility GetBackgroundVisibility() const override
	{
		if (BackgroundVisibilityOverride.IsSet())
		{
			return BackgroundVisibilityOverride.GetValue();
		}
		return IsChatMinimized() ? EVisibility::Hidden : EVisibility::Visible;
	}

	virtual bool HideChatChrome() const override
	{
		return bHideChrome;
	}

	virtual void SetActive(bool bIsActive) override
	{
		IsChatActive = bIsActive;
		if (IsChatActive)
		{
			SetFocus();
		}
	}

	virtual bool IsActive() const override
	{
		return IsChatActive;
	}

	virtual void AddCustomSlashCommands(TArray<TSharedRef<ICustomSlashCommand>>& InCommsCommands) override
	{
		CustomSlashCommands = InCommsCommands;
	}

	virtual TArray<TSharedRef<ICustomSlashCommand>>& GetCustomSlashCommands() override
	{
		return CustomSlashCommands;
	}

	virtual void AddTeamCommsCommands(TArray<TSharedRef<ICustomSlashCommand>>& InCommsCommands) override
	{
		TeamCommsCommands = InCommsCommands;
	}

	virtual TArray<TSharedRef<ICustomSlashCommand>>& GetTeamCommsCommands() override
	{
		return TeamCommsCommands;
	}

	virtual void SetMessageStaleTime(float InTime) override
	{
		MessageStaleTime = InTime;
	}

	virtual float GetMessageStaleTime() override
	{
		return MessageStaleTime;
	}

	virtual void SetMessageExpireTime(float InTime) override
	{
		MessageExpireTime = InTime;
	}

	virtual float GetMessageExpireTime() override
	{
		return MessageExpireTime;
	}

	virtual int32 GetMaxChatCharacters() override
	{
		return MaxChatLength;
	}

	virtual bool IsChatMinimizeEnabled() override
	{
		return ChatMinimizeEnabled;
	}

	virtual void SetChatMinimized(bool bIsMinimized) override
	{
		if (!IsChatMinimizeEnabled())
		{
			return;
		}

		ChatMinimized = bIsMinimized;
		if (ChatMinimized)
		{
			ChatListVisibility = EVisibility::HitTestInvisible;
			RequestFadeChat();
		}
		else
		{
			RequestChatFade = false;
			ChatAutoFaded = false;
		}
	}

	virtual bool IsChatMinimized() const override
	{
		return (ChatMinimizeEnabled && ChatMinimized) || bHideChrome;
	}

	virtual bool IsAutoFaded() const override
	{
		return (ChatMinimized || bHideChrome) && ChatAutoFaded;
	}

	virtual void SetTabVisibilityOverride(EVisibility InTabVisibilityOverride) override
	{
		TabVisibilityOverride = InTabVisibilityOverride;
	}

	virtual void ClearTabVisibilityOverride() override
	{
		TabVisibilityOverride.Reset();
	}

	virtual void SetEntryVisibilityOverride(EVisibility InEntryVisibilityOverride) override
	{
		EntryVisibilityOverride = InEntryVisibilityOverride;
	}

	virtual void ClearEntryVisibilityOverride() override
	{
		EntryVisibilityOverride.Reset();
	}

	virtual void SetBackgroundVisibilityOverride(EVisibility InBackgroundVisibilityOverride) override
	{
		BackgroundVisibilityOverride = InBackgroundVisibilityOverride;
	}

	virtual void ClearBackgroundVisibilityOverride() override
	{
		BackgroundVisibilityOverride.Reset();
	}

	virtual void SetChatListVisibilityOverride(EVisibility InChatVisibilityOverride) override
	{
		ChatListVisibilityOverride = InChatVisibilityOverride;
	}

	virtual void ClearChatListVisibilityOverride() override
	{
		ChatListVisibilityOverride.Reset();
	}

	virtual void SetActiveTab(TWeakPtr<FChatViewModel> InActiveTab) override
	{
		ActiveTab = InActiveTab;
	}

	virtual EChatMessageType::Type GetActiveTabChannel() override
	{
		return ActiveTab.IsValid() ? ActiveTab.Pin()->GetDefaultChannelType() : EChatMessageType::Invalid;
	}

	virtual void SendLiveStreamMessage(const FString& LiveStreamMessage) override
	{
		OnLiveStreamMessageSentEvent().Broadcast(LiveStreamMessage);
	}

	virtual bool ShouldAutoRelease() override
	{
		return AutoReleaseFocus;
	}

	virtual void SetAutoReleaseFocus(bool InAutoRelease) override
	{
		AutoReleaseFocus = InAutoRelease;
	}

	virtual void SetIsWindowed(bool bInIsWindowed) override
	{
		bIsWindowed = bInIsWindowed;
	}

	virtual bool IsWindowed() override
	{
		return bIsWindowed;
	}

	virtual void RegenerateChatWindows() override
	{
		OnRegenerateChatWindows().Broadcast();
	}

	virtual void AddCustomDecorator(const TSharedRef<ITextDecorator>& InDecorator, const ISlateStyle* InStyle) override
	{
		CustomDecorators.Add(FSocialDecoratorData(InDecorator, InStyle));
	}

	virtual const TArray<FSocialDecoratorData>& GetCustomDecorators() override
	{
		return CustomDecorators;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, IChatDisplayService::FChatListUpdated, FChatListUpdated);

	virtual FChatListUpdated& OnChatListUpdated() override
	{
		return ChatListUpdatedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, IChatDisplayService::FOnFriendsChatMessageCommitted, FOnFriendsChatMessageCommitted);

	virtual FOnFriendsChatMessageCommitted& OnChatMessageCommitted() override
	{
		return ChatMessageCommittedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, IChatDisplayService::FOnSendLiveSteamMessageEvent, FOnSendLiveSteamMessageEvent);

	virtual FOnSendLiveSteamMessageEvent& OnLiveStreamMessageSentEvent() override
	{
		return SendLiveStreamkMessageEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, IChatDisplayService::FOnFocusReleasedEvent, FOnFocusReleasedEvent);

	virtual FOnFocusReleasedEvent& OnFocuseReleasedEvent() override
	{
		return OnFocusReleasedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, FChatDisplayService::FChatListSetFocus, FChatListSetFocus);

	virtual FChatListSetFocus& OnChatListSetFocus() override
	{
		return ChatSetFocusEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, FChatDisplayService::FClearChatEntryEvent, FClearChatEntryEvent);

	virtual FClearChatEntryEvent& OnClearChatEntry() override
	{
		return ClearChatEntryEvent;
	}

	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, FChatDisplayService::FChatListMinimized, FChatListMinimized);

	virtual FChatListMinimized& OnChatMinimized() override
	{
		return ChatMinimizedEvent;
	}


	DECLARE_DERIVED_EVENT(FChatDisplayServiceImpl, FChatDisplayService::FRegenerateChatWindows, FRegenerateChatWindows);

	virtual FRegenerateChatWindows& OnRegenerateChatWindows() override
	{
		return RegenerateChatWindowsEvent;
	}

private:
	void RequestFadeChat()
	{
		if (ChatFadeInterval > -1)
		{
			RequestChatFade = true;
			ChatFadeDelay = ChatFadeInterval;
		}
		ChatAutoFaded = false;
		OnChatMinimized().Broadcast();
	}

	void SetChatEntryVisibility(bool Visible)
	{
		if (Visible)
		{
			ChatEntryVisibility = EVisibility::Visible;
			ChatAutoFaded = false;
			RequestChatFade = false;
		}
		else
		{
			ChatEntryVisibility = EVisibility::Hidden;
			OnFocuseReleasedEvent().Broadcast();
			RequestFadeChat();
		}
	}

	void HandleChatMessageReceived(TSharedRef<FFriendChatMessage> NewMessage)
	{
		if (IsChatMinimizeEnabled() || bHideChrome)
		{
			ChatFadeDelay = ChatFadeInterval;
			ChatAutoFaded = false;
		}
	}

	bool HandleTick(float DeltaTime)
	{
		if (!ChatAutoFaded && RequestChatFade && ChatFadeDelay > 0)
		{
			ChatFadeDelay -= DeltaTime;
			if (ChatFadeDelay <= 0)
			{
				ChatAutoFaded = true;
			}
		}

		return true;
	}

	void Initialize()
	{
		ChatService->OnChatMessageAdded().AddSP(this, &FChatDisplayServiceImpl::HandleChatMessageReceived);

		TickDelegate = FTickerDelegate::CreateSP(this, &FChatDisplayServiceImpl::HandleTick);
		TickerHandle = FTicker::GetCoreTicker().AddTicker(TickDelegate);
	}

	FChatDisplayServiceImpl(const TSharedRef<IChatCommunicationService>& InChatService)
		: ChatService(InChatService)
		, bHideChrome(false)
		, ChatFadeInterval(-1.0f)
		, MinimizedChatMessageNum(3)
		, ChatOrientation(EChatOrientationType::COT_Horizontal)
		, ChatEntryVisibility(EVisibility::Visible)
		, ChatListVisibility(EVisibility::Visible)
		, IsChatActive(true)
		, ChatMinimizeEnabled(true)
		, ChatMinimized(true)
		, RequestChatFade(true)
		, ChatAutoFaded(false)
		, AutoReleaseFocus(false)
		, FadeBackgroundEnabled(true)
		, MessageStaleTime(20.f)
		, MessageExpireTime(15.f)
		, MaxChatLength(250)
		, bIsWindowed(false) {}

private:
	TSharedRef<IChatCommunicationService> ChatService;
	bool bHideChrome;
	float ChatFadeDelay;
	float ChatFadeInterval;
	int32 MinimizedChatMessageNum;
	EChatOrientationType::Type ChatOrientation;
	EVisibility ChatEntryVisibility;
	EVisibility ChatListVisibility;
	bool IsChatActive;
	bool ChatMinimizeEnabled;
	bool ChatMinimized;
	bool RequestChatFade;
	bool ChatAutoFaded;
	TOptional<bool> CachedMinimize;
	bool AutoReleaseFocus;
	bool FadeBackgroundEnabled;
	float MessageStaleTime;
	float MessageExpireTime;
	int32 MaxChatLength;
	bool bIsWindowed;

	TOptional<EVisibility> TabVisibilityOverride;
	TOptional<EVisibility> EntryVisibilityOverride;
	TOptional<EVisibility> BackgroundVisibilityOverride;
	TOptional<EVisibility> ChatListVisibilityOverride;

	FChatListUpdated ChatListUpdatedEvent;
	FOnFriendsChatMessageCommitted ChatMessageCommittedEvent;
	FOnSendLiveSteamMessageEvent SendLiveStreamkMessageEvent;
	FOnFocusReleasedEvent OnFocusReleasedEvent;

	FChatListSetFocus ChatSetFocusEvent;
	FClearChatEntryEvent ClearChatEntryEvent;
	FChatListMinimized ChatMinimizedEvent;
	FRegenerateChatWindows RegenerateChatWindowsEvent;

	TWeakPtr<FChatViewModel> ActiveTab;

	TArray<TSharedRef<ICustomSlashCommand>> CustomSlashCommands;
	TArray<TSharedRef<ICustomSlashCommand>> TeamCommsCommands;

	TArray<FSocialDecoratorData> CustomDecorators;

	FTickerDelegate TickDelegate;
	FDelegateHandle TickerHandle;

	friend FChatDisplayServiceFactory;
};

TSharedRef<FChatDisplayService> FChatDisplayServiceFactory::Create(const TSharedRef<IChatCommunicationService>& ChatService)
{
	TSharedRef<FChatDisplayServiceImpl> DisplayService = MakeShareable(new FChatDisplayServiceImpl(ChatService));
	DisplayService->Initialize();
	return DisplayService;
}
