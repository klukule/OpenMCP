// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatEntryViewModel.h"
#include "ChatViewModel.h"

#include "FriendsNavigationService.h"
#include "FriendsChatMarkupService.h"
#include "ChatDisplayService.h"
#include "GameAndPartyService.h"
#include "FriendsAndChatAnalytics.h"

#define LOCTEXT_NAMESPACE ""

class FChatEntryViewModelImpl
	: public FChatEntryViewModel
{
public:
	virtual void SetChatViewModel(TSharedRef<FChatViewModel> InActiveChatViewModel) override
	{
		ActiveChatViewModel = InActiveChatViewModel;
	}

	virtual FText GetChatDisconnectText() const override
	{
		if (MessageService->IsThrottled())
		{
			return LOCTEXT("Throttled", "Throttled. Please wait...");
		}
		if (MessageService->GetOnlineStatus() == EOnlinePresenceState::Offline)
		{
			return LOCTEXT("LostConnection", "Unable to connect to the chat server");
		}
		if (ActiveChatViewModel.IsValid() && ActiveChatViewModel->GetDefaultChannelType() == EChatMessageType::Whisper)
		{
			if (PLATFORM_PS4)
			{
				if (ActiveChatViewModel->GetSelectedFriendViewModel().IsValid())
				{
					return LOCTEXT("FriendUnavailable_WithDisplayNamePS4", "Unavailable for chat");
				}
				else
				{
					return LOCTEXT("FriendUnavailablePS4", "Select Friend from the Friends list");
				}
			}
			else
			{
				if (ActiveChatViewModel->GetSelectedFriendViewModel().IsValid())
				{
					return LOCTEXT("FriendUnavailable_WithDisplayName", "Unavailable. Type \"/\" for options ");
				}
				else
				{
					return LOCTEXT("FriendUnavailable", "Type \"/\" for options");
				}
			}
		}
		else if (ChatDisplayService->IsWindowed() && ActiveChatViewModel.IsValid() && ActiveChatViewModel->GetOutgoingChatChannel() == EChatMessageType::Whisper)
		{
			if (!ActiveChatViewModel->GetSelectedFriendViewModel().IsValid() || !ActiveChatViewModel->GetSelectedFriendViewModel()->IsOnline())
			{
				return LOCTEXT("FriendUnavailable_WindowedMode", "Unavailable for chat");
			}
		}
		return FText::GetEmpty();
	}

	virtual bool ShouldCaptureFocus() override
	{
		if (ActiveChatViewModel.IsValid())
		{
			return ActiveChatViewModel->ShouldCaptureFocus();
		}
		return false;
	}

	virtual EChatMessageType::Type GetMarkupChannel() const override
	{
		const EChatMessageType::Type MarkupChannel = MarkupService->GetMarkupChannel();
		if (MarkupChannel != EChatMessageType::Invalid)
		{
			return MarkupChannel;
		}
		else if (ActiveChatViewModel.IsValid())
		{
			return ActiveChatViewModel->GetDefaultChannelType();
		}
		return EChatMessageType::Invalid;
	}

	virtual FReply HandleChatKeyEntry(const FKeyEvent& KeyEvent) override
	{
		ChatDisplayService->ChatEntered();

		bIgnoreSpace = AllowMarkup() && MarkupService->HandleChatKeyEntry(KeyEvent);

		return bIgnoreSpace ? FReply::Handled() : FReply::Unhandled();
	}

	virtual void HandleChatTextChanged(const FText Message, const FText PlainText) override
	{
		if (AllowMarkup())
		{
			MarkupService->SetInputText(Message.ToString(), PlainText.ToString());
			if (!Message.IsEmpty())
			{
				ChatDisplayService->ChatEntered();
			}
		}
	}

	virtual void SetInvalidEntry() override
	{
		if (AllowMarkup())
		{
			MarkupService->SetInvalidEntry();
		}
	}

	virtual FText GetValidatedInput() override
	{
		return MarkupService->GetValidatedInput();
	}

	virtual bool SendMessage(const FText NewMessage, const FText PlainText) override
	{
		bool bSuccess = true;
		bool bMessageSent = false;
		if (!AllowMarkup() || !MarkupService->SendMessage(NewMessage.ToString(), PlainText.ToString()))
		{
			if (!PlainText.IsEmptyOrWhitespace())
			{
				if (!PlainText.IsEmpty() && ActiveChatViewModel.IsValid())
				{
					EChatMessageType::Type MessageChannel = ActiveChatViewModel->GetOutgoingChatChannel();
					if (GamePartyService->ShouldCombineGameChatIntoPartyTab())
					{
						if (MessageChannel == EChatMessageType::Party && GamePartyService->ShouldUseGameChatForPartyOutput())
						{
							MessageChannel = EChatMessageType::Game;
						}
					}

					switch (MessageChannel)
					{
					case EChatMessageType::Whisper:
						{
							TSharedPtr<FFriendViewModel> SelectedFriend = ActiveChatViewModel->GetSelectedFriendViewModel();
							if (SelectedFriend.IsValid() && SelectedFriend->IsOnline())
							{
								bSuccess = MessageService->SendPrivateMessage(SelectedFriend->GetFriendItem(), PlainText.ToString());
								bMessageSent = true;
							}
						}
						break;
					case EChatMessageType::Party:
						{
							FChatRoomId PartyChatRoomId = GamePartyService->GetPartyChatRoomId();
							if (GamePartyService->IsInPartyChat() && !PartyChatRoomId.IsEmpty())
							{
								bSuccess = MessageService->SendRoomMessage(PartyChatRoomId, PlainText.ToString());
								bMessageSent = true;

								MessageService->GetAnalytics()->RecordChannelChat(TEXT("Party"));
							}
						}
						break;
					case EChatMessageType::Team:
						{
							FChatRoomId TeamChatRoomId = GamePartyService->GetTeamChatRoomId();
							if (GamePartyService->IsInTeamChat() && !TeamChatRoomId.IsEmpty())
							{
								bSuccess = MessageService->SendRoomMessage(TeamChatRoomId, PlainText.ToString());
								bMessageSent = true;

								MessageService->GetAnalytics()->RecordChannelChat(TEXT("Team"));
							}
						}
						break;
					case EChatMessageType::Global:
						{
							bSuccess = MessageService->SendRoomMessage(FString(), PlainText.ToString());
							MessageService->GetAnalytics()->RecordChannelChat(TEXT("Global"));
							bMessageSent = true;
						}
						break;
					case EChatMessageType::Game:
						{
							MessageService->SendGameMessage(PlainText.ToString());
							MessageService->GetAnalytics()->RecordChannelChat(TEXT("Game"));
							bMessageSent = true;
							bSuccess = true;
						}
						break;
					case EChatMessageType::LiveStreaming:
						{
							ChatDisplayService->SendLiveStreamMessage(PlainText.ToString());
							MessageService->GetAnalytics()->RecordChannelChat(TEXT("LiveStreaming"));
							bMessageSent = true;
							bSuccess = true;
						}
						break;
					}
					ChatDisplayService->MessageCommitted();
				}
			}
			else
			{
				ChatDisplayService->EmptyMessageCommitted();
			}
		}

		if (MarkupService.IsValid())
		{
			MarkupService->CloseChatTips();
		}

		return bSuccess;
	}

	virtual bool IsChatConnected() const override
	{
		if (MessageService->IsThrottled())
		{
			return false;
		}

		bool bConnected = MessageService->GetOnlineStatus() != EOnlinePresenceState::Offline;

		if (ActiveChatViewModel.IsValid())
		{
			if (ActiveChatViewModel->GetDefaultChannelType() == EChatMessageType::Whisper ||
				(ChatDisplayService->IsWindowed() && ActiveChatViewModel->GetOutgoingChatChannel() == EChatMessageType::Whisper))
			{
				bConnected &= ActiveChatViewModel->GetSelectedFriendViewModel().IsValid() &&
					ActiveChatViewModel->GetSelectedFriendViewModel()->IsOnline() &&
					ActiveChatViewModel->GetSelectedFriendViewModel()->GetFriendItem()->GetInviteStatus() == EInviteStatus::Accepted &&
					ActiveChatViewModel->GetSelectedFriendViewModel()->IsWhisperEnabled();
			}
		}
		return bConnected;
	}

	virtual bool IsChatThrottled() const override
	{
		return MessageService->IsThrottled();
	}

	virtual bool IsChatReadOnly() const override
	{
		if (PLATFORM_PS4 || ChatDisplayService->IsWindowed())
		{
			return !IsChatConnected();
		}
		else
		{
			return IsChatThrottled();
		}
	}

	virtual TSharedPtr<FFriendViewModel> GetFriendViewModel(const FString InUserID, const FText Username) override
	{
		if (ActiveChatViewModel.IsValid())
		{
			return ActiveChatViewModel->GetFriendViewModel(InUserID, Username);
		}
		return NULL;
	}

	virtual void SetFocus() override
	{
		OnChatListSetFocus().Broadcast();
	}

	virtual void ChatLostFocus() override
	{
		ChatDisplayService->ChatLostFocus();
	}

	virtual void SetErrorText(const FText& InErrorText) override
	{
		ErrorText = InErrorText;
	}

	virtual const FText& GetErrorText() const override
	{
		return ErrorText;
	}

	virtual bool CheckCharacterLimit(const FText& CurrentText) override
	{
		int32 OverLimit = CurrentText.ToString().Len() - ChatDisplayService->GetMaxChatCharacters();

		if (OverLimit == 1)
		{
			SetErrorText(LOCTEXT("OneCharacterOverLimitFmt", "1 Character Over Limit"));
			return false;
		}
		else if (OverLimit > 1)
		{
			SetErrorText(FText::Format(LOCTEXT("TooManyCharactersFmt", "{0} Characters Over Limit"), FText::AsNumber(OverLimit)));
			return false;
		}

		SetErrorText(FText());
		return true;
	}

	virtual int32 GetMaxChatCharacters() override
	{
		return ChatDisplayService->GetMaxChatCharacters();
	}

	virtual bool IgnoreNextSpace() override
	{
		return bIgnoreSpace;
	}

	DECLARE_DERIVED_EVENT(FChatEntryViewModelImpl, FChatEntryViewModel::FChatTextValidatedEvent, FChatTextValidatedEvent);

	virtual FChatTextValidatedEvent& OnTextValidated() override
	{
		return ChatTextValidatedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatEntryViewModelImpl, FChatEntryViewModel::FChatEntrySetFocusEvent, FChatEntrySetFocusEvent);

	virtual FChatEntrySetFocusEvent& OnChatListSetFocus() override
	{
		return ChatListSetFocusEvent;
	}

	DECLARE_DERIVED_EVENT(FChatEntryViewModelImpl, FChatEntryViewModel::FClearChatEntryEvent, FClearChatEntryEvent);

	virtual FClearChatEntryEvent& OnClearChatEntry() override
	{
		return ClearChatEntryEvent;
	}

private:
	void HandleOnTextValidated()
	{
		OnTextValidated().Broadcast();
	}

	void HandleChatListFocused(bool bShowMarkup)
	{
		if (bShowMarkup)
		{
			MarkupService->ShowSlashCommands();
		}
		SetFocus();
	}

	void HandleClearChatEntry()
	{
		OnClearChatEntry().Broadcast();
	}

	void Initialize()
	{
		ChatDisplayService->OnChatListSetFocus().AddSP(this, &FChatEntryViewModelImpl::HandleChatListFocused);
		ChatDisplayService->OnClearChatEntry().AddSP(this, &FChatEntryViewModelImpl::HandleClearChatEntry);

		if (MarkupService.IsValid())
		{
			MarkupService->OnValidateInputReady().AddSP(this, &FChatEntryViewModelImpl::HandleOnTextValidated);
		}
	}

	bool AllowMarkup()
	{
		return MarkupService.IsValid();
	}

	FChatEntryViewModelImpl(
		const TSharedRef<FMessageService>& InMessageService,
		const TSharedRef<FChatDisplayService>& InChatDisplayService,
		const TSharedPtr<FFriendsChatMarkupService>& InMarkupService,
		const TSharedRef<FGameAndPartyService>& InGamePartyService)
		: MessageService(InMessageService)
		, ChatDisplayService(InChatDisplayService)
		, MarkupService(InMarkupService)
		, GamePartyService(InGamePartyService)
		, ErrorText(FText::GetEmpty())
		, bIgnoreSpace(false) {}

private:
	TSharedRef<FMessageService> MessageService;
	TSharedRef<FChatDisplayService> ChatDisplayService;
	TSharedPtr<FFriendsChatMarkupService> MarkupService;
	TSharedRef<FGameAndPartyService> GamePartyService;

	FChatEntrySetFocusEvent ChatListSetFocusEvent;
	FChatTextValidatedEvent ChatTextValidatedEvent;
	FClearChatEntryEvent ClearChatEntryEvent;

	TSharedPtr<FChatViewModel> ActiveChatViewModel;
	FText ErrorText;
	bool bIgnoreSpace;

	friend FChatEntryViewModelFactory;
};

TSharedRef<FChatEntryViewModel> FChatEntryViewModelFactory::Create(
	const TSharedRef<FMessageService>& MessageService,
	const TSharedRef<FChatDisplayService>& ChatDisplayService,
	const TSharedPtr<FFriendsChatMarkupService>& MarkupService,
	const TSharedRef<FGameAndPartyService>& GamePartyService)
{
	TSharedRef<FChatEntryViewModelImpl> ViewModel(new FChatEntryViewModelImpl(MessageService, ChatDisplayService, MarkupService, GamePartyService));
	ViewModel->Initialize();
	return ViewModel;
}

#undef LOCTEXT_NAMESPACE
