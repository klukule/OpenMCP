// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IChatTip
{
public:
	virtual FText GetTipText() = 0;
	virtual FText GetTipTextParam() { return FText::GetEmpty(); };
	virtual bool IsEnabled() = 0;
	virtual bool IsValidForType(EChatMessageType::Type ChatChannel) = 0;
	virtual bool IsValidForToken(FString& NavigationToken) { return true; }
	virtual bool CanFillFromSpace() { return true; }
	virtual FReply ExecuteTip() = 0;
	virtual void ExecuteCommand() = 0;
};

class FFriendsChatMarkupService
	: public TSharedFromThis<FFriendsChatMarkupService>
{
public:
	virtual ~FFriendsChatMarkupService() {}

	virtual void AddCustomSlashMarkupCommand(TArray<TSharedRef<class ICustomSlashCommand>>& InCustomSlashCommands) = 0;

	virtual void AddTeamCommsCommand(TArray<TSharedRef<class ICustomSlashCommand>>& InCustomSlashCommands) = 0;

	virtual bool HandleChatKeyEntry(const FKeyEvent& KeyEvent) = 0;

	virtual void SetInputText(const FString InputText, const FString PlainText, bool ForceDisplayTip = false) = 0;

	virtual void SetInvalidEntry() = 0;

	virtual bool SendMessage(const FString NewMessage, const FString PlainText) = 0;

	virtual void CloseChatTips() = 0;

	virtual void ShowSlashCommands() = 0;

	virtual void ClearMarkup() = 0;

	virtual void SetValidatedText(FString InputText) = 0;

	virtual void SetMarkupChannel(EChatMessageType::Type ChatChannel) = 0;

	virtual FText GetValidatedInput() = 0;

	virtual void SetSelectedFriend(TSharedPtr<class FFriendViewModel> FriendViewModel) = 0;

	virtual void SetNextValidFriend() = 0;

	virtual void SetPreviousValidFriend() = 0;

	virtual bool IsAtEndOfFriendsList() = 0;

	virtual bool IsAtStartOfFriendsList() = 0;

	virtual void SetLastMessageFriend(TSharedPtr<const FUniqueNetId> SenderId) = 0;

	virtual void NavigateToChannel(EChatMessageType::Type ChatChannel) = 0;

	virtual void NotifyCommandExecuted() = 0;

	virtual void PerformTipAction(EChatActionType::Type Action) = 0;

	virtual bool IsActionTipEnabled(EChatActionType::Type Action) = 0;

	virtual TArray<TSharedRef<IChatTip>>& GetChatTips() = 0;

	virtual TSharedPtr<IChatTip> GetActiveTip() = 0;

	virtual EChatMessageType::Type GetMarkupChannel() const = 0;

	virtual bool IsReplyTargetValid() const = 0;

	DECLARE_EVENT(FFriendsChatMarkupService, FChatInputUpdated);
	virtual FChatInputUpdated& OnInputUpdated() = 0;

	DECLARE_EVENT_OneParam(FFriendsChatMarkupService, FChatTipSelected, TSharedRef<IChatTip> /* Chat Tip Selected */);
	virtual FChatTipSelected& OnChatTipSelected() = 0;

	DECLARE_EVENT_OneParam(FFriendsChatMarkupService, FChatTipAvailable, bool);
	virtual FChatTipAvailable& OnChatTipAvailable() = 0;

	DECLARE_EVENT(FFriendsChatMarkupService, FValidatedChatReadyEvent);
	virtual FValidatedChatReadyEvent& OnValidateInputReady() = 0;

	DECLARE_EVENT_OneParam(FFriendsChatMarkupService, FSendLiveStreamMessageEvent, const FString& /*message*/)
	virtual FSendLiveStreamMessageEvent& OnSendLiveStreamMessageEvent() = 0;
};

IFACTORY(TSharedRef< FFriendsChatMarkupService >, IFriendsChatMarkupService, bool bEnableSlashCommands, bool bEnableGlobalChat, bool bAllowTeamChat, const TSharedRef<class FChatDisplayService>& InChatDisplayService);

FACTORY(TSharedRef<IFriendsChatMarkupServiceFactory>, FFriendsChatMarkupServiceFactory,
        const TSharedRef<class IChatCommunicationService >& CommunicationService,
        const TSharedRef<class FFriendsNavigationService>& NavigationService,
        const TSharedRef<class IFriendListFactory>& FriendsListFactory,
        const TSharedRef<class FGameAndPartyService>& InGamePartyService,
        const TSharedRef<class FFriendsService> & InFriendsService);
