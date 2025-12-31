// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

namespace EChatOrientationType
{
	enum Type
	{
		COT_Horizontal,
		COT_Vertical,
	};
};

class IChatDisplayService
{
public:
	virtual void SetMinimizeEnabled(bool InMinimizeEnabled) = 0;
	virtual void SetListFadeTime(float InListFadeTime) = 0;
	virtual void SetMaxChatLength(int32 InMaxChatLength) = 0;
	virtual void SetMinimizedChatMessageNum(int32 NumberOfChatMessages) = 0;
	virtual void SetHideChrome(bool bInHideChrome) = 0;
	virtual void SetChatOrientation(EChatOrientationType::Type InChatOrientation) = 0;
	virtual EChatOrientationType::Type GetChatOrientation() = 0;
	virtual void SetFocus(bool bShowMarkup = false) = 0;
	virtual void SetActive(bool bIsActive) = 0;
	virtual bool IsActive() const = 0;
	virtual void AddCustomSlashCommands(TArray<TSharedRef<class ICustomSlashCommand>>& CustomSlashCommands) = 0;
	virtual void AddTeamCommsCommands(TArray<TSharedRef<class ICustomSlashCommand>>& CustomSlashCommands) = 0;
	virtual void SetMessageStaleTime(float InTime) = 0;
	virtual void SetMessageExpireTime(float InTime) = 0;
	virtual void SetAutoReleaseFocus(bool AutoRelease) = 0;
	virtual void RegenerateChatWindows() = 0;
	virtual void AddCustomDecorator(const TSharedRef<class ITextDecorator>& InDecorator, const ISlateStyle* InStyle = nullptr) = 0;

	DECLARE_EVENT(IChatDisplayService, FOnFriendsChatMessageCommitted)
	virtual FOnFriendsChatMessageCommitted& OnChatMessageCommitted() = 0;

	DECLARE_EVENT_OneParam(IChatDisplayService, FOnSendLiveSteamMessageEvent, /*struct*/ const FString& /* the message */)
	virtual FOnSendLiveSteamMessageEvent& OnLiveStreamMessageSentEvent() = 0;

	DECLARE_EVENT(IChatDisplayService, FOnFocusReleasedEvent)
	virtual FOnFocusReleasedEvent& OnFocuseReleasedEvent() = 0;

	DECLARE_EVENT(IChatDisplayService, FChatListUpdated)
	virtual FChatListUpdated& OnChatListUpdated() = 0;
};
