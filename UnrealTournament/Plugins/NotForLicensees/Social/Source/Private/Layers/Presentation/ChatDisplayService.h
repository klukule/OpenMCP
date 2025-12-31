// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FChatDisplayService
	: public IChatDisplayService
	, public TSharedFromThis<FChatDisplayService>
{
public:
	virtual void ChatEntered() = 0;

	virtual void MessageCommitted(bool bSkipClearFocus = false) = 0;

	virtual void EmptyMessageCommitted() = 0;

	virtual void ChatLostFocus() = 0;

	virtual EVisibility GetEntryBarVisibility() const = 0;

	virtual EVisibility GetChatHeaderVisibiliy() const = 0;

	virtual EVisibility GetChatWindowVisibiliy() const = 0;

	virtual EVisibility GetChatMinimizedVisibility() const = 0;

	virtual EVisibility GetChatListVisibility() const = 0;

	virtual int32 GetMinimizedChatMessageNum() const = 0;

	virtual void SetFadeBackgroundEnabled(bool bEnabled) = 0;

	virtual bool IsFadeBackgroundEnabled() const = 0;

	virtual EVisibility GetBackgroundVisibility() const = 0;

	virtual bool HideChatChrome() const = 0;

	virtual bool IsChatMinimizeEnabled() = 0;

	virtual void SetChatMinimized(bool bIsMinimized) = 0;

	virtual bool IsChatMinimized() const = 0;

	virtual bool IsAutoFaded() const = 0;

	virtual void SetTabVisibilityOverride(EVisibility TabVisibility) = 0;

	virtual void ClearTabVisibilityOverride() = 0;

	virtual void SetEntryVisibilityOverride(EVisibility EntryVisibility) = 0;

	virtual void ClearEntryVisibilityOverride() = 0;

	virtual void SetBackgroundVisibilityOverride(EVisibility BackgroundVisibility) = 0;

	virtual void ClearBackgroundVisibilityOverride() = 0;

	virtual void SetChatListVisibilityOverride(EVisibility ChatVisibility) = 0;

	virtual void ClearChatListVisibilityOverride() = 0;

	virtual void SetActiveTab(TWeakPtr<class FChatViewModel> ActiveTab) = 0;

	virtual EChatMessageType::Type GetActiveTabChannel() = 0;

	virtual TArray<TSharedRef<class ICustomSlashCommand>>& GetCustomSlashCommands() = 0;

	virtual TArray<TSharedRef<class ICustomSlashCommand>>& GetTeamCommsCommands() = 0;

	virtual float GetMessageStaleTime() = 0;

	virtual float GetMessageExpireTime() = 0;

	virtual int32 GetMaxChatCharacters() = 0;

	virtual void SendLiveStreamMessage(const FString& GameMessage) = 0;

	virtual bool ShouldAutoRelease() = 0;

	virtual void SetIsWindowed(bool bWindowed) = 0;

	virtual bool IsWindowed() = 0;

	virtual const TArray<struct FSocialDecoratorData>& GetCustomDecorators() = 0;

	virtual ~FChatDisplayService() {}

	DECLARE_EVENT_OneParam(FChatDisplayService, FChatListSetFocus, bool /*Show Markup */)

	virtual FChatListSetFocus& OnChatListSetFocus() = 0;

	DECLARE_EVENT(FChatDisplayService, FClearChatEntryEvent)

	virtual FClearChatEntryEvent& OnClearChatEntry() = 0;

	DECLARE_EVENT(FChatDisplayService, FChatListMinimized)

	virtual FChatListMinimized& OnChatMinimized() = 0;

	DECLARE_EVENT(FChatDisplayService, FRegenerateChatWindows)

	virtual FRegenerateChatWindows& OnRegenerateChatWindows() = 0;
};

FACTORY(TSharedRef< FChatDisplayService >, FChatDisplayService, const TSharedRef<IChatCommunicationService>& ChatService);
