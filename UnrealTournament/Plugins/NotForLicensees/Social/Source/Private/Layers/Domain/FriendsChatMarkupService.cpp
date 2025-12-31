// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsChatMarkupService.h"
#include "IChatCommunicationService.h"
#include "FriendsNavigationService.h"
#include "GameAndPartyService.h"
#include "FriendsService.h"
#include "ChatDisplayService.h"
#include "FriendViewModel.h"
#include "FriendListViewModel.h"
#include "IFriendItem.h"
#include "IFriendList.h"

#define LOCTEXT_NAMESPACE ""

class FFriendsChatMarkupServiceFactoryFactory;
class FFriendsChatMarkupServiceFactoryImpl;

namespace EChatMarkupState
{
	enum Type
	{
		Empty,
		NoMarkup,
		MarkupDetected,
		Navigating,
		ActionTip,
		SelectingFriend,
		FriendValidated,
		CustomActions,
		TeamComms,
		Invalid
	};
};

struct FProcessedInput
{
	FProcessedInput()
		: MarkupState(EChatMarkupState::Empty)
		, ChatChannel(EChatMessageType::Invalid)
		, ActionType(EChatActionType::Invalid)
		, NeedsTip(false)
		, FoundMatch(false)
		, HasFriendToken(false)
		, FillFromSpace(false) {}

	EChatMarkupState::Type MarkupState;
	EChatMessageType::Type ChatChannel;
	EChatActionType::Type ActionType;

	FString Message;
	bool NeedsTip;
	bool FoundMatch;
	bool HasFriendToken;
	bool FillFromSpace;

	TArray<TSharedPtr<FFriendViewModel>> ValidFriends;
	TArray<TSharedPtr<FFriendViewModel>> MatchedFriends;
	TSharedPtr<FFriendViewModel> SelectedFriend;
	TSharedPtr<IChatTip> SelectedChatTip;
	TArray<TSharedPtr<IChatTip>> NavigationTips;
	TArray<TSharedPtr<IChatTip>> ActionTips;
	TArray<TSharedPtr<IChatTip>> ValidCustomTips;
	FString MarkupString;
	FString ValidatedMessage;
	FString PlainTextMessage;

	void Clear()
	{
		ChatChannel = EChatMessageType::Invalid;
		MarkupState = EChatMarkupState::Empty;
		ActionType = EChatActionType::Invalid;

		ValidFriends.Empty();
		MatchedFriends.Empty();
		ValidCustomTips.Empty();
		NavigationTips.Empty();
		SelectedChatTip.Reset();
		SelectedFriend.Reset();
		ActionTips.Empty();
		NeedsTip = false;
		FoundMatch = false;
		HasFriendToken = false;
		FillFromSpace = false;
		MarkupString.Empty();
		ValidatedMessage.Empty();
		PlainTextMessage.Empty();
	}
};

class FChatActionTip : public IChatTip
{
public:
	virtual FText GetTipText() override
	{
		return CommandTextToken;
	}

	virtual FText GetTipTextParam() override
	{
		return EChatActionType::ShortcutParamString(ActionType);
	}

	virtual bool IsEnabled() override
	{
		return MarkupService->IsActionTipEnabled(ActionType);
	}

	virtual bool IsValidForType(EChatMessageType::Type ChatChannel) override
	{
		return false;
	}

	virtual bool IsValidForToken(FString& NavigationToken) override
	{
		return CommandToken.Contains(NavigationToken);
	}

	virtual FReply ExecuteTip() override
	{
		MarkupService->PerformTipAction(ActionType);
		return FReply::Handled();
	}

	virtual void ExecuteCommand() override
	{
		MarkupService->PerformTipAction(ActionType);
	}

	FChatActionTip(const TSharedRef<FFriendsChatMarkupService>& InMarkupService, EChatActionType::Type InActionType)
		: MarkupService(InMarkupService)
		, ActionType(InActionType)
	{
		CommandTextToken = EChatActionType::ToText(InActionType);
		CommandToken = EChatActionType::ShortcutString(InActionType);
	}

	virtual ~FChatActionTip() {}

private:
	TSharedRef<FFriendsChatMarkupService> MarkupService;
	EChatActionType::Type ActionType;
	FString CommandToken;
	FText CommandTextToken;
};

class FChatTip : public IChatTip
{
public:
	virtual FText GetTipText() override
	{
		return FText::FromString(EChatMessageType::ShortcutString(ChatChannel));
	}

	virtual FText GetTipTextParam() override
	{
		return EChatMessageType::ShortcutParamString(ChatChannel);
	}

	virtual bool IsValidForType(EChatMessageType::Type InChatChannel) override
	{
		return ChatChannel == InChatChannel;
	}

	virtual bool IsValidForToken(FString& NavigationToken) override
	{
		return EChatMessageType::ShortcutString(ChatChannel).Contains(NavigationToken);
	}

	virtual bool IsEnabled() override
	{
		return true;
	}

	virtual FReply ExecuteTip() override
	{
		MarkupService->SetMarkupChannel(ChatChannel);
		return FReply::Handled();
	}

	virtual void ExecuteCommand() override
	{
		if (ChatChannel != EChatMessageType::Whisper)
		{
			MarkupService->NavigateToChannel(ChatChannel);
		}
		else
		{
			ExecuteTip();
		}
	}

	FChatTip(const TSharedRef<FFriendsChatMarkupService>& InMarkupService, EChatMessageType::Type InChatChannel)
		: MarkupService(InMarkupService)
		, ChatChannel(InChatChannel) {}

	virtual ~FChatTip() {}

private:
	TSharedRef<FFriendsChatMarkupService> MarkupService;
	EChatMessageType::Type ChatChannel;
};

class FFriendChatTip : public IChatTip
{
public:
	virtual FText GetTipText() override
	{
		if (ChatActionType == EChatActionType::Mute || ChatActionType == EChatActionType::UnMute)
		{
			return FText::Format(LOCTEXT("MarkupMuteTip", "{0} {1}"), FText::FromString(EChatActionType::ShortcutString(ChatActionType)), FText::FromString(FriendItem->GetName()));
		}
		return FText::Format(LOCTEXT("MarkupFriendTip", "{0} {1}"), FText::FromString(EChatMessageType::ShortcutString(EChatMessageType::Whisper)), FText::FromString(FriendItem->GetName()));
	}

	virtual bool IsValidForType(EChatMessageType::Type ChatChannel) override
	{
		return true;
	}

	virtual bool IsEnabled() override
	{
		return true;
	}

	virtual FReply ExecuteTip() override
	{
		MarkupService->SetSelectedFriend(FriendItem);
		return FReply::Handled();
	}

	virtual void ExecuteCommand() override
	{
		MarkupService->SetSelectedFriend(FriendItem);
	}

	FFriendChatTip(const TSharedRef<FFriendsChatMarkupService>& InMarkupService, TSharedRef<FFriendViewModel> InFriendItem, EChatActionType::Type InChatActionType = EChatActionType::Invalid)
		: MarkupService(InMarkupService)
		, FriendItem(InFriendItem)
		, ChatActionType(InChatActionType) {}

	virtual ~FFriendChatTip() {}

private:
	TSharedRef<FFriendsChatMarkupService> MarkupService;
	TSharedRef<FFriendViewModel> FriendItem;
	EChatActionType::Type ChatActionType;
};

class FCustomActionChatTip : public IChatTip
{
public:
	virtual FText GetTipText() override
	{
		return FText::FromString(CustomSlashCommand->GetCommandToken());
	}

	virtual bool IsValidForType(EChatMessageType::Type ChatChannel) override
	{
		return true;
	}

	virtual bool IsEnabled() override
	{
		return CustomSlashCommand->IsEnabled();
	}

	virtual FReply ExecuteTip() override
	{
		CustomSlashCommand->ExecuteCommand();
		MarkupService->NotifyCommandExecuted();
		return FReply::Handled();
	}

	virtual void ExecuteCommand() override
	{
		CustomSlashCommand->ExecuteCommand();
		MarkupService->NotifyCommandExecuted();
	}

	bool IsEnabled(const FString& NavigationToken)
	{
		if (CustomSlashCommand->GetCommandToken().ToUpper().StartsWith(NavigationToken.ToUpper()))
		{
			return CustomSlashCommand->IsEnabled();
		}
		return false;
	}

	bool CanExecute(const FString& NavigationToken)
	{
		return NavigationToken.ToUpper() == CustomSlashCommand->GetCommandToken().ToUpper();
	}

	virtual bool CanFillFromSpace()
	{
		return bFillFromSpace;
	}

	FCustomActionChatTip(const TSharedRef<FFriendsChatMarkupService>& InMarkupService, TSharedRef<ICustomSlashCommand> InCustomSlashCommand, bool bInFillFromSpace = true)
		: MarkupService(InMarkupService)
		, CustomSlashCommand(InCustomSlashCommand)
		, bFillFromSpace(bInFillFromSpace) {}

	virtual ~FCustomActionChatTip() {}

private:
	TSharedRef<FFriendsChatMarkupService> MarkupService;
	TSharedRef<ICustomSlashCommand> CustomSlashCommand;
	bool bFillFromSpace;
};

class FInvalidChatTip : public IChatTip
{
public:
	virtual FText GetTipText() override
	{
		if (InvalidReason.IsEmpty())
		{
			return LOCTEXT("InvalidChatTip", "Invalid markup");
		}
		return InvalidReason;
	}

	virtual bool IsValidForType(EChatMessageType::Type ChatChannel) override
	{
		return true;
	}

	virtual bool IsEnabled() override
	{
		return true;
	}

	virtual FReply ExecuteTip() override
	{
		if (MarkupService.IsValid())
		{
			MarkupService->NotifyCommandExecuted();
		}
		return FReply::Handled();
	}

	virtual void ExecuteCommand() override
	{
		if (MarkupService.IsValid())
		{
			MarkupService->NotifyCommandExecuted();
		}
	}

	FInvalidChatTip(const TSharedRef<FFriendsChatMarkupService>& InMarkupService, FText InInvalidReason)
		: MarkupService(InMarkupService)
		, InvalidReason(InInvalidReason) {}

	FInvalidChatTip()
		: InvalidReason(FText::GetEmpty()) {}

	virtual ~FInvalidChatTip() {}

private:
	TSharedPtr<FFriendsChatMarkupService> MarkupService;
	FText InvalidReason;
};


class FFriendsChatMarkupServiceImpl
	: public FFriendsChatMarkupService
{
public:
	virtual void SetInputText(const FString InInputText, const FString InPlainText, bool InForceDisplayTip) override
	{
		ProcessInputText(InInputText, InPlainText);
	}

	virtual void SetInvalidEntry() override
	{
		bInvalidEntry = true;
	}

	virtual bool HandleChatKeyEntry(const FKeyEvent& KeyEvent) override
	{
		bool bHandled = false;

		if (KeyEvent.GetKey() == EKeys::PageUp || KeyEvent.GetKey() == EKeys::PageDown)
		{
			NavigationService->HandlePageKey(KeyEvent.GetKey() == EKeys::PageUp ? true : false);
			bHandled = true;
		}
		else if (KeyEvent.GetKey() == EKeys::Tab || KeyEvent.GetKey() == EKeys::Enter)
		{
			if (ProcessedInput->SelectedChatTip.IsValid())
			{
				if (KeyEvent.GetKey() == EKeys::Enter)
				{
					ProcessedInput->SelectedChatTip->ExecuteCommand();
				}
				else
				{
					ProcessedInput->SelectedChatTip->ExecuteTip();
				}
				bHandled = true;
			}
			else if (KeyEvent.GetKey() == EKeys::Tab)
			{
				NavigationService->CycleChatChannel(KeyEvent.IsShiftDown() || KeyEvent.IsRightShiftDown() || KeyEvent.IsShiftDown());
				bHandled = true;
			}
		}
		else if (KeyEvent.GetKey() == EKeys::SpaceBar && ProcessedInput->SelectedChatTip.IsValid() && ProcessedInput->SelectedChatTip->CanFillFromSpace())
		{
			if (ProcessedInput->ChatChannel != EChatMessageType::Whisper || (ProcessedInput->MarkupState == EChatMarkupState::SelectingFriend && ProcessedInput->HasFriendToken))
			{
				ProcessedInput->FillFromSpace = true;
				ProcessedInput->SelectedChatTip->ExecuteTip();
				bHandled = true;
			}
		}
		else if (ProcessedInput->MarkupState == EChatMarkupState::MarkupDetected
			|| ProcessedInput->MarkupState == EChatMarkupState::SelectingFriend
			|| ProcessedInput->MarkupState == EChatMarkupState::TeamComms
			|| ProcessedInput->MarkupState == EChatMarkupState::ActionTip)
		{
			if (KeyEvent.GetKey() == EKeys::Up)
			{
				SetPreviousCommand();
				bHandled = true;
			}
			else if (KeyEvent.GetKey() == EKeys::Down)
			{
				SetNextCommand();
				bHandled = true;
			}
			else if (KeyEvent.GetKey() == EKeys::Escape)
			{
				OnChatTipAvailable().Broadcast(false);
				ChatDisplayService->EmptyMessageCommitted();
				bHandled = true;
			}
		}
		else if (KeyEvent.GetKey() == EKeys::Escape)
		{
			bHandled = true;
			ProcessedInput->Clear();
			ChatDisplayService->EmptyMessageCommitted();
		}

		return bHandled;
	}

	virtual bool SendMessage(const FString NewMessage, const FString PlainText)
	{
		bool bMessageProcessed = false;
		if (ProcessedInput->MarkupState == EChatMarkupState::FriendValidated)
		{
			if (ProcessedInput->Message.IsEmpty())
			{
				NavigationService->SetOutgoingChatFriend(ProcessedInput->SelectedFriend->GetFriendItem());
			}
			else
			{
				NavigationService->SetOutgoingChatFriend(ProcessedInput->SelectedFriend->GetFriendItem(), false);

				if (ProcessedInput->SelectedFriend->IsWhisperEnabled())
				{
					CommunicationService->SendPrivateMessage(ProcessedInput->SelectedFriend->GetFriendItem(), ProcessedInput->Message);
				}
			}
			ProcessedInput->Clear();
			ChatDisplayService->MessageCommitted(true);
			bMessageProcessed = true;
		}
		else if (ProcessedInput->MarkupState == EChatMarkupState::Navigating)
		{
			switch (ProcessedInput->ChatChannel)
			{
			case EChatMessageType::Global:
				{
					CommunicationService->SendRoomMessage(FString(), ProcessedInput->Message);
					ChatDisplayService->MessageCommitted();
				}
				break;
			case EChatMessageType::Party:
				{
					if (GamePartyService->ShouldUseGameChatForPartyOutput())
					{
						CommunicationService->SendGameMessage(ProcessedInput->Message);
						ChatDisplayService->MessageCommitted();
					}
					else
					{
						FChatRoomId PartyChatRoomId = GamePartyService->GetPartyChatRoomId();
						CommunicationService->SendRoomMessage(PartyChatRoomId, ProcessedInput->Message);
						ChatDisplayService->MessageCommitted();
					}
				}
				break;
			case EChatMessageType::Team:
				{
					FChatRoomId TeamChatRoomId = GamePartyService->GetTeamChatRoomId();
					CommunicationService->SendRoomMessage(TeamChatRoomId, ProcessedInput->Message);
					ChatDisplayService->MessageCommitted();
				}
				break;
			case EChatMessageType::Game:
				{
					CommunicationService->SendGameMessage(ProcessedInput->Message);
					ChatDisplayService->MessageCommitted();
				}
			default:
				break;
			}

			ProcessedInput->Clear();
			bMessageProcessed = true;
		}
		else if (ProcessedInput->MarkupState != EChatMarkupState::Empty)
		{
			ProcessedInput->Clear();
			bMessageProcessed = true;
		}

		return bMessageProcessed;
	}

	virtual void SetValidatedText(FString InInputText) override
	{
		if (InInputText.StartsWith(TEXT("/")) && ProcessedInput->NeedsTip)
		{
			if (ProcessedInput->FillFromSpace)
			{
				InInputText = InInputText.TrimTrailing();
				ProcessedInput->FillFromSpace = false;
			}
			OnChatTipAvailable().Broadcast(true);
		}
		ProcessedInput->ValidatedMessage = InInputText;
		OnValidateInputReady().Broadcast();
	}

	virtual void SetMarkupChannel(EChatMessageType::Type ChatChannel) override
	{
		ProcessedInput->ChatChannel = ChatChannel;
		ProcessedInput->MarkupString = EChatMessageType::ShortcutString(ChatChannel);
		if (ChatChannel == EChatMessageType::Whisper)
		{
			ProcessedInput->MarkupState = EChatMarkupState::SelectingFriend;
		}
		else
		{
			ProcessedInput->MarkupState = EChatMarkupState::Navigating;
			ProcessedInput->SelectedChatTip.Reset();
		}

		ProcessedInput->ValidatedMessage = ProcessedInput->MarkupString;
		if (!ProcessedInput->FillFromSpace)
		{
			ProcessedInput->ValidatedMessage += TEXT(" ");
		}
		ProcessedInput->FillFromSpace = false;
		ProcessedInput->Message = TEXT("");
		OnValidateInputReady().Broadcast();
	}

	virtual void AddCustomSlashMarkupCommand(TArray<TSharedRef<ICustomSlashCommand>>& InCustomSlashCommands) override
	{
		CustomSlashCommands = InCustomSlashCommands;
		CustomChatTips.Empty();
		for (const auto& ChatCommand : CustomSlashCommands)
		{
			CustomChatTips.Add(MakeShareable(new FCustomActionChatTip(SharedThis(this), ChatCommand)));
		}
	}

	virtual void AddTeamCommsCommand(TArray<TSharedRef<ICustomSlashCommand>>& InCommands) override
	{
		TeamCommsCommand = InCommands;
		TeamCommsTips.Empty();
		for (const auto& ChatCommand : TeamCommsCommand)
		{
			TeamCommsTips.Add(MakeShareable(new FCustomActionChatTip(SharedThis(this), ChatCommand, false)));
		}
	}

	virtual void CloseChatTips() override
	{
		ProcessedInput->SelectedChatTip.Reset();
		OnChatTipAvailable().Broadcast(false);
	}

	virtual void ShowSlashCommands() override
	{
		SetValidatedText(TEXT("/"));
	}

	virtual void ClearMarkup() override
	{
		CloseChatTips();
		SetValidatedText(TEXT(""));
	}

	virtual FText GetValidatedInput() override
	{
		return FText::FromString(ProcessedInput->ValidatedMessage);
	}

	virtual void SetSelectedFriend(TSharedPtr<FFriendViewModel> FriendViewModel) override
	{
		if (ProcessedInput->ActionType == EChatActionType::Mute || ProcessedInput->ActionType == EChatActionType::UnMute)
		{
			SetMuteMember(FriendViewModel);
		}
		else
		{
			SetFriendViewModel(FriendViewModel);
		}
		ProcessedInput->MatchedFriends.Empty();
		ProcessedInput->SelectedChatTip.Reset();
	}

	virtual void SetNextValidFriend() override
	{
		GetFriendViewModels();
		if (FriendViewModels.Num() > 0)
		{
			if (MarkupFriendViewModel.IsValid())
			{
				int32 FriendIndex = FriendViewModels.Find(MarkupFriendViewModel);
				FriendIndex++;
				if (FriendIndex > FriendViewModels.Num() - 1)
				{
					MarkupFriendViewModel = FriendViewModels[0];
					NavigationService->SetOutgoingChatFriend(FriendViewModels[0]->GetFriendItem());
				}
				else
				{
					MarkupFriendViewModel = FriendViewModels[FriendIndex];
					NavigationService->SetOutgoingChatFriend(FriendViewModels[FriendIndex]->GetFriendItem());
				}
			}
			else
			{
				MarkupFriendViewModel = FriendViewModels[0];
			}

			if (MarkupFriendViewModel.IsValid())
			{
				NavigationService->SetOutgoingChatFriend(MarkupFriendViewModel->GetFriendItem());
			}
		}
	}

	virtual void SetPreviousValidFriend() override
	{
		GetFriendViewModels();
		if (FriendViewModels.Num() > 0)
		{
			if (MarkupFriendViewModel.IsValid())
			{
				int32 FriendIndex = FriendViewModels.Find(MarkupFriendViewModel);
				FriendIndex--;
				if (FriendIndex < 0)
				{
					MarkupFriendViewModel = FriendViewModels[FriendViewModels.Num() - 1];
					NavigationService->SetOutgoingChatFriend(FriendViewModels[FriendViewModels.Num() - 1]->GetFriendItem());
				}
				else
				{
					MarkupFriendViewModel = FriendViewModels[FriendIndex];
					NavigationService->SetOutgoingChatFriend(FriendViewModels[FriendIndex]->GetFriendItem());
				}
			}
			else
			{
				MarkupFriendViewModel = FriendViewModels[FriendViewModels.Num() - 1];
			}

			if (MarkupFriendViewModel.IsValid())
			{
				NavigationService->SetOutgoingChatFriend(MarkupFriendViewModel->GetFriendItem());
			}
		}
	}

	virtual bool IsAtEndOfFriendsList() override
	{
		GetFriendViewModels();
		return FriendViewModels.Num() && MarkupFriendViewModel == FriendViewModels.Last();
	}

	virtual bool IsAtStartOfFriendsList() override
	{
		GetFriendViewModels();
		return FriendViewModels.Num() && MarkupFriendViewModel == FriendViewModels[0];
	}

	virtual void SetLastMessageFriend(TSharedPtr<const FUniqueNetId> SenderId) override
	{
		if (!RecentFriendViewModel.IsValid() || RecentFriendViewModel->GetFriendItem()->GetUniqueID() != SenderId)
		{
			for (const auto& Friend : GetFriendViewModels())
			{
				if (Friend->GetFriendItem()->GetUniqueID() == SenderId)
				{
					RecentFriendViewModel = Friend;
					break;
				}
			}
		}
	}

	virtual void NavigateToChannel(EChatMessageType::Type ChatChannel) override
	{
		NavigationService->ChangeViewChannel(ChatChannel);
		SetValidatedText(TEXT(""));
		ProcessedInput->Clear();
		CloseChatTips();
	}

	virtual void NotifyCommandExecuted() override
	{
		SetValidatedText(TEXT(""));
		ProcessedInput->Clear();
		CloseChatTips();
	}

	virtual void PerformTipAction(EChatActionType::Type Action) override
	{
		switch (Action)
		{
		case EChatActionType::Reply:
			if (IsReplyTargetValid())
			{
				NavigationService->SetOutgoingChatFriend(RecentFriendViewModel->GetFriendItem());
				NavigationService->ChangeChatChannel(EChatMessageType::Whisper);
				NotifyCommandExecuted();
			}
			NavigateToChannel(EChatMessageType::Whisper);
			break;
		case EChatActionType::NaviateToWhisper:
			NavigateToChannel(EChatMessageType::Whisper);
			break;
		case EChatActionType::Mute:
		case EChatActionType::UnMute:
			{
				ProcessedInput->MarkupState = EChatMarkupState::ActionTip;
				ProcessedInput->ActionType = Action;
				FString MuteText = EChatActionType::ShortcutString(Action);
				if (!ProcessedInput->FillFromSpace)
				{
					MuteText += TEXT(" ");
				}
				SetValidatedText(MuteText);
			}
			break;
		case EChatActionType::Invalid:
			break;
		default:
			break;
		}
	}

	virtual bool IsActionTipEnabled(EChatActionType::Type Action) override
	{
		switch (Action)
		{
		case EChatActionType::Reply:
			return IsReplyTargetValid();
			break;
		case EChatActionType::Mute:
		case EChatActionType::UnMute:
			return GamePartyService->IsInTeamChat();
			break;
		case EChatActionType::Invalid:
			return false;
			break;
		default:
			return true;
		}
	}

	virtual TArray<TSharedRef<IChatTip>>& GetChatTips() override
	{
		return ChatTipArray;
	}

	virtual TSharedPtr<IChatTip> GetActiveTip() override
	{
		return ProcessedInput->SelectedChatTip;
	}

	virtual EChatMessageType::Type GetMarkupChannel() const override
	{
		if (ProcessedInput.IsValid())
		{
			return ProcessedInput->ChatChannel;
		}
		return EChatMessageType::Invalid;
	}

	virtual bool IsReplyTargetValid() const override
	{
		return RecentFriendViewModel.IsValid() && RecentFriendViewModel->IsOnline();
	}

	DECLARE_DERIVED_EVENT(FFriendsChatMarkupServiceImpl, FFriendsChatMarkupService::FChatInputUpdated, FChatInputUpdated);

	virtual FChatInputUpdated& OnInputUpdated() override
	{
		return ChatInputUpdatedEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsChatMarkupServiceImpl, FFriendsChatMarkupService::FChatTipSelected, FChatTipSelected);

	virtual FChatTipSelected& OnChatTipSelected() override
	{
		return ChatTipSelectedEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsChatMarkupServiceImpl, FFriendsChatMarkupService::FChatTipAvailable, FChatTipAvailable);

	virtual FChatTipAvailable& OnChatTipAvailable() override
	{
		return ChatTipAvailableEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsChatMarkupServiceImpl, FFriendsChatMarkupService::FValidatedChatReadyEvent, FValidatedChatReadyEvent);

	virtual FValidatedChatReadyEvent& OnValidateInputReady() override
	{
		return ValidatedChatReadyEvent;
	}

	DECLARE_DERIVED_EVENT(FFriendsChatMarkupServiceImpl, FFriendsChatMarkupService::FSendLiveStreamMessageEvent, FSendLiveStreamMessageEvent)

	virtual FSendLiveStreamMessageEvent& OnSendLiveStreamMessageEvent() override
	{
		return SendLiveStreamMessageEvent;
	}

private:
	void ProcessInputText(FString InInputText, FString InPlainText)
	{
		ChatTipArray.Empty();
		ProcessedInput->ValidCustomTips.Empty();
		bool bDisplayInvalidTip = bInvalidEntry;
		bInvalidEntry = false;

		if (bEnableSlahCommands)
		{
			if (InInputText.StartsWith(TEXT("/")))
			{
				FString NavigationToken, Remainder;
				if (InPlainText.Contains(TEXT(" ")))
				{
					InPlainText.Split(TEXT(" "), &NavigationToken, &Remainder);
				}
				else
				{
					NavigationToken = InPlainText;
				}

				switch (ProcessedInput->MarkupState)
				{
				case EChatMarkupState::Empty:
				case EChatMarkupState::NoMarkup:
				case EChatMarkupState::MarkupDetected:
					{
						ProcessedInput->MarkupState = EChatMarkupState::MarkupDetected;
						GetValidMarkupTips(InInputText);
						GenerateTips();
					}
					break;
				case EChatMarkupState::Navigating:
					if (NavigationToken != EChatMessageType::ShortcutString(ProcessedInput->ChatChannel))
					{
						ProcessedInput->Clear();
						ProcessInputText(InInputText, InPlainText);
						return;
					}
					else
					{
						ProcessedInput->Message = Remainder;
					}
					break;
				case EChatMarkupState::ActionTip:
					{
						if (NavigationToken != EChatActionType::ShortcutString(ProcessedInput->ActionType))
						{
							ProcessedInput->Clear();
							ProcessInputText(InInputText, InPlainText);
							return;
						}
						else
						{
							ProcessActions(Remainder);
						}
					}
					break;
				case EChatMarkupState::SelectingFriend:
				case EChatMarkupState::FriendValidated:
					{
						if (NavigationToken != EChatMessageType::ShortcutString(EChatMessageType::Whisper))
						{
							ProcessedInput->Clear();
							ProcessInputText(InInputText, InPlainText);
							return;
						}
						else
						{
							ProcessWhisperState(Remainder);
						}
					}
					break;
				case EChatMarkupState::CustomActions:
				case EChatMarkupState::TeamComms:
				case EChatMarkupState::Invalid:

				default:
					break;
				}
			}
			else if (TeamCommsTips.Num())
			{
				ProcessedInput->Clear();
				bool bGenerateTips = false;
				for (const auto& TeamCommsTip : TeamCommsTips)
				{
					if (TeamCommsTip->IsEnabled(InPlainText))
					{
						ProcessedInput->MarkupState = EChatMarkupState::TeamComms;
						ProcessedInput->ValidCustomTips.Add(TeamCommsTip);
						bGenerateTips = true;
					}
				}

				if (bGenerateTips)
				{
					GenerateTips();
				}
			}
			else
			{
				ProcessedInput->Clear();
				if (bDisplayInvalidTip)
				{
					GenerateTips();
				}
			}
		}
		else
		{
			ProcessedInput->Clear();
			ProcessedInput->Message = InPlainText;
		}

		OnChatTipAvailable().Broadcast(ChatTipArray.Num() > 0);
	}

	void ProcessActions(const FString& NavigationToken)
	{
		switch (ProcessedInput->ActionType)
		{
		case EChatActionType::Mute:
		case EChatActionType::UnMute:
			{
				ProcessMuteState(NavigationToken);
			}
			break;
		}
	}

	void ProcessWhisperState(const FString& RemainingToken)
	{
		if (ProcessedInput->MarkupState == EChatMarkupState::FriendValidated)
		{
			if (ProcessedInput->SelectedFriend.IsValid())
			{
				FString Message = RemainingToken;
				if (!Message.RemoveFromStart(ProcessedInput->SelectedFriend->GetName() + TEXT(" ")))
				{
					ProcessedInput->MarkupState = EChatMarkupState::SelectingFriend;
					ProcessWhisperState(RemainingToken);
				}
				else
				{
					ProcessedInput->Message = Message;
				}
			}
		}
		else
		{
			ProcessFriendsList(RemainingToken);
			if (ProcessedInput->MatchedFriends.Num())
			{
				ProcessedInput->MarkupState = EChatMarkupState::FriendValidated;
				ProcessWhisperState(RemainingToken);
			}
			else
			{
				ProcessedInput->MarkupState = EChatMarkupState::SelectingFriend;
				if (RemainingToken.Len() > 0)
				{
					ProcessedInput->HasFriendToken = true;
				}
				else
				{
					ProcessedInput->HasFriendToken = false;
				}
				GenerateTips();
			}
		}
	}

	void SetFriendViewModel(TSharedPtr<FFriendViewModel> FriendViewModel)
	{
		if (FriendViewModel.IsValid())
		{
			FFormatNamedArguments Args;
			Args.Add(TEXT("SenderName"), FText::FromString(FriendViewModel->GetName()));
			Args.Add(TEXT("ActionType"), FText::FromString(EChatMessageType::ShortcutString(EChatMessageType::Whisper)));

			FText ValidatedText = FText::Format(NSLOCTEXT("FFriendsChatMarkupService", "DisplayNameAndMessage", "{ActionType} {SenderName}"), Args);

			ProcessedInput->MarkupString = EChatMessageType::ShortcutString(EChatMessageType::Whisper) + TEXT(" ") + FriendViewModel->GetName();
			ProcessedInput->ValidatedMessage = ProcessedInput->MarkupString;
			if (!ProcessedInput->FillFromSpace)
			{
				ProcessedInput->ValidatedMessage += TEXT(" ");
			}
			ProcessedInput->FillFromSpace = false;
			ProcessedInput->Message.Empty();

			ProcessedInput->SelectedFriend = FriendViewModel;
			ProcessedInput->ValidFriends.Empty();
			ProcessedInput->ValidFriends.Add(FriendViewModel);
			ProcessedInput->NeedsTip = false;
			OnValidateInputReady().Broadcast();
		}
		else
		{
			ValidatedInputString.Empty();
			ProcessedInput->SelectedFriend = nullptr;
		}
	}

	void ProcessMuteState(const FString& TokenString)
	{
		FString PotentialName = TokenString.Left(25).Replace(TEXT(" "), TEXT(""));
		ProcessedInput->ValidFriends.Empty();
		ProcessedInput->MatchedFriends.Empty();

		bool bIsMuting = ProcessedInput->ActionType == EChatActionType::Mute;

		if (!PotentialName.IsEmpty())
		{
			for (const auto& Friend : GetMuteViewModels())
			{
				if (TokenString.EndsWith(TEXT(" ")) && Friend->GetNameNoSpaces() == PotentialName)
				{
					if (FriendsService->IsPlayerMuted(Friend->GetFriendItem()->GetUniqueID()) != bIsMuting)
					{
						ProcessedInput->MatchedFriends.Add(Friend);
					}
				}
				else if (Friend->GetNameNoSpaces().Contains(PotentialName))
				{
					if (FriendsService->IsPlayerMuted(Friend->GetFriendItem()->GetUniqueID()) != bIsMuting)
					{
						ProcessedInput->ValidFriends.Add(Friend);
					}
				}
			}
		}
		else
		{
			for (const auto& Friend : GetMuteViewModels())
			{
				if (FriendsService->IsPlayerMuted(Friend->GetFriendItem()->GetUniqueID()) != bIsMuting)
				{
					ProcessedInput->ValidFriends.Add(Friend);
				}
			}
		}
		GenerateTips();
	}

	void SetMuteMember(TSharedPtr<FFriendViewModel> FriendViewModel)
	{
		FFormatNamedArguments Args;
		Args.Add(TEXT("SenderName"), FText::FromString(FriendViewModel->GetName()));

		if (ProcessedInput->ActionType == EChatActionType::Mute)
		{
			FriendsService->MutePlayer(FriendViewModel->GetFriendItem()->GetUniqueID());
			FText ValidatedText = FText::Format(NSLOCTEXT("FFriendsChatMarkupService", "PlayerMuted", "{SenderName} Muted"), Args);
			CommunicationService->InsertMessage(ValidatedText, EChatMessageType::GameAdmin);
		}
		else if (ProcessedInput->ActionType == EChatActionType::UnMute)
		{
			FriendsService->UnmutePlayer(FriendViewModel->GetFriendItem()->GetUniqueID());
			FText ValidatedText = FText::Format(NSLOCTEXT("FFriendsChatMarkupService", "PlayerUnMuted", "{SenderName} UnMuted"), Args);
			CommunicationService->InsertMessage(ValidatedText, EChatMessageType::GameAdmin);
		}
		NotifyCommandExecuted();
	}

	void GenerateTips()
	{
		ProcessedInput->SelectedChatTip.Reset();
		ChatTipArray.Empty();
		if (ProcessedInput->ChatChannel == EChatMessageType::Whisper)
		{
			if (!ProcessedInput->HasFriendToken)
			{
				ChatTipArray.Add(NavigateToWhisperTip.ToSharedRef());
			}

			if (ProcessedInput->ValidFriends.Num())
			{
				for (const auto& Friend : ProcessedInput->ValidFriends)
				{
					ChatTipArray.Add(MakeShareable(new FFriendChatTip(SharedThis(this), Friend.ToSharedRef())));
				}
			}
			else
			{
				ChatTipArray.Add(MakeShareable(new FInvalidChatTip(SharedThis(this), LOCTEXT("InvalidChatTip_NoFriends", "No matching friends currently online"))));
			}
		}
		else if (ProcessedInput->ActionType == EChatActionType::Mute || ProcessedInput->ActionType == EChatActionType::UnMute)
		{
			if (ProcessedInput->ValidFriends.Num())
			{
				for (const auto& Friend : ProcessedInput->ValidFriends)
				{
					ChatTipArray.Add(MakeShareable(new FFriendChatTip(SharedThis(this), Friend.ToSharedRef(), ProcessedInput->ActionType)));
				}
			}
			else
			{
				if (ProcessedInput->ActionType == EChatActionType::Mute)
				{
					ChatTipArray.Add(MakeShareable(new FInvalidChatTip(SharedThis(this), LOCTEXT("InvalidChatTip_NoMuteFriends", "No one to mute"))));
				}
				else
				{
					ChatTipArray.Add(MakeShareable(new FInvalidChatTip(SharedThis(this), LOCTEXT("InvalidChatTip_NoUnMuteFriends", "No one muted"))));
				}
			}
		}
		else if (ProcessedInput->ChatChannel == EChatMessageType::Navigation)
		{
			for (const auto& SlashCommand : ProcessedInput->NavigationTips)
			{
				if (SlashCommand->IsEnabled())
				{
					ChatTipArray.Add(SlashCommand.ToSharedRef());
				}
			}

			for (const auto& SlashCommand : ProcessedInput->ValidCustomTips)
			{
				if (SlashCommand->IsEnabled())
				{
					ChatTipArray.Add(SlashCommand.ToSharedRef());
				}
			}
		}
		else if (ProcessedInput->MarkupState == EChatMarkupState::TeamComms)
		{
			for (const auto& SlashCommand : ProcessedInput->ValidCustomTips)
			{
				if (SlashCommand->IsEnabled())
				{
					ChatTipArray.Add(SlashCommand.ToSharedRef());
				}
			}
		}
		else if (ProcessedInput->ChatChannel != EChatMessageType::Invalid)
		{
			bool bAddedPartyChat = false;
			for (const auto& ChatTip : CommmonChatTips)
			{
				if (ProcessedInput->ChatChannel == EChatMessageType::Empty || ChatTip->IsValidForType(ProcessedInput->ChatChannel))
				{
					if (ChatTip->IsValidForType(EChatMessageType::Party))
					{
						if (GamePartyService->IsInPartyChat())
						{
							ChatTipArray.Add(ChatTip);
							bAddedPartyChat = true;
						}
						else if (GamePartyService->ShouldCombineGameChatIntoPartyTab() && !bAddedPartyChat && GamePartyService->IsInGameChat())
						{
							ChatTipArray.Add(ChatTip);
							bAddedPartyChat = true;
						}
					}
					else if (ChatTip->IsValidForType(EChatMessageType::Team))
					{
						if (GamePartyService->IsInTeamChat())
						{
							ChatTipArray.Add(ChatTip);
						}
					}
					else if (ChatTip->IsValidForType(EChatMessageType::Game))
					{
						if (GamePartyService->IsInGameChat())
						{
							ChatTipArray.Add(ChatTip);
						}
					}
					else if (ChatTip->IsEnabled())
					{
						ChatTipArray.Add(ChatTip);
					}
				}
			}

			if (ProcessedInput->ChatChannel == EChatMessageType::Empty)
			{
				for (const auto& ChatTip : CustomChatTips)
				{
					if (ChatTip->IsEnabled())
					{
						ChatTipArray.Add(ChatTip);
					}
				}
			}
		}

		if (ChatTipArray.Num() > 0)
		{
			ProcessedInput->SelectedChatTip = ChatTipArray[0];
			SelectedChatIndex = 0;
		}
		else
		{
			if (ProcessedInput->MarkupState == EChatMarkupState::Empty)
			{
				ChatTipArray.Add(MakeShareable(new FInvalidChatTip(SharedThis(this), LOCTEXT("InvalidChatTip_NoValidChannel", "Invalid channel"))));
			}
			else
			{
				ChatTipArray.Add(MakeShareable(new FInvalidChatTip()));
			}
		}

		OnInputUpdated().Broadcast();
	}

	void SetNextCommand()
	{
		if (ProcessedInput->SelectedChatTip.IsValid() && ChatTipArray.Num() > 0)
		{
			SelectedChatIndex++;
			if (SelectedChatIndex > ChatTipArray.Num() - 1)
			{
				SelectedChatIndex = 0;
			}
			ProcessedInput->SelectedChatTip = ChatTipArray[SelectedChatIndex];
			OnChatTipSelected().Broadcast(ProcessedInput->SelectedChatTip.ToSharedRef());
		}
	}

	void SetPreviousCommand()
	{
		if (ProcessedInput->SelectedChatTip.IsValid() && ChatTipArray.Num() > 0)
		{
			SelectedChatIndex--;
			if (SelectedChatIndex < 0)
			{
				SelectedChatIndex = ChatTipArray.Num() - 1;
			}
			ProcessedInput->SelectedChatTip = ChatTipArray[SelectedChatIndex];
			OnChatTipSelected().Broadcast(ProcessedInput->SelectedChatTip.ToSharedRef());
		}
	}

	void ProcessFriendsList(const FString& TokenString)
	{
		FString PotentialName = TokenString.Left(25).Replace(TEXT(" "), TEXT(""));
		ProcessedInput->ValidFriends.Empty();
		ProcessedInput->MatchedFriends.Empty();

		if (!PotentialName.IsEmpty())
		{
			for (const auto& Friend : GetFriendViewModels())
			{
				if (TokenString.EndsWith(TEXT(" ")) && Friend->GetNameNoSpaces() == PotentialName)
				{
					ProcessedInput->MatchedFriends.Add(Friend);
				}
				else if (Friend->GetNameNoSpaces().Contains(PotentialName))
				{
					ProcessedInput->ValidFriends.Add(Friend);
				}
			}
		}
		else
		{
			for (const auto& Friend : GetFriendViewModels())
			{
				ProcessedInput->ValidFriends.Add(Friend);
			}
		}
	}

	void GetValidMarkupTips(FString& NavigationToken)
	{
		ProcessedInput->NavigationTips.Empty();
		for (const auto& CommonChatTip : CommmonChatTips)
		{
			if (CommonChatTip->IsValidForToken(NavigationToken))
			{
				if (CommonChatTip->IsValidForType(EChatMessageType::Party))
				{
					if (GamePartyService->IsInPartyChat() || GamePartyService->ShouldUseGameChatForPartyOutput())
					{
						ProcessedInput->NavigationTips.Add(CommonChatTip);
					}
				}
				else if (CommonChatTip->IsValidForType(EChatMessageType::Game))
				{
					if (!GamePartyService->ShouldCombineGameChatIntoPartyTab() && GamePartyService->IsInGameChat())
					{
						ProcessedInput->NavigationTips.Add(CommonChatTip);
					}
				}
				else if (CommonChatTip->IsValidForType(EChatMessageType::Team))
				{
					if (GamePartyService->IsInTeamChat())
					{
						ProcessedInput->NavigationTips.Add(CommonChatTip);
					}
				}
				else if (CommonChatTip->IsValidForType(EChatMessageType::LiveStreaming))
				{
					if (GamePartyService->IsLiveStreaming())
					{
						ProcessedInput->NavigationTips.Add(CommonChatTip);
					}
				}
				else
				{
					ProcessedInput->NavigationTips.Add(CommonChatTip);
				}
			}
		}

		for (const auto& CustomChatTip : CustomChatTips)
		{
			if (CustomChatTip->IsEnabled(NavigationToken))
			{
				ProcessedInput->ValidCustomTips.Add(CustomChatTip);
			}
		}

		if (ProcessedInput->NavigationTips.Num())
		{
			ProcessedInput->ChatChannel = EChatMessageType::Navigation;
		}
	}

	TArray<TSharedPtr<FFriendViewModel>> GetFriendViewModels()
	{
		CreateFriendsList();
		return FriendViewModels;
	}

	TSharedPtr<FFriendViewModel> FindFriendViewModel(FString UserName)
	{
		for (const auto& Friend : FriendViewModels)
		{
			if (Friend->GetName() == UserName)
			{
				return Friend;
			}
		}
		return nullptr;
	}

	void CreateFriendsList()
	{
		if (!FriendsList.IsValid())
		{
			FriendsList = FriendsListFactory->Create(EFriendsDisplayLists::DefaultDisplay);
			FriendsList->OnFriendsListUpdated().AddSP(this, &FFriendsChatMarkupServiceImpl::HandleFriendListUpdated);
			HandleFriendListUpdated();
		}
	}

	void HandleFriendListUpdated()
	{
		TArray<TSharedPtr<FFriendViewModel>> AllFriendViewModels;
		FriendViewModels.Empty();
		FriendsList->GetFriendList(AllFriendViewModels);
		for (const auto& Friend : AllFriendViewModels)
		{
			const EOnlinePresenceState::Type PresenceState = Friend->GetOnlineStatus();
			if (PresenceState == EOnlinePresenceState::Online || PresenceState == EOnlinePresenceState::Away || PresenceState == EOnlinePresenceState::ExtendedAway)
			{
				if (Friend->IsWhisperEnabled())
				{
					FriendViewModels.Add(Friend);
				}
			}
		}
	}

	TArray<TSharedPtr<FFriendViewModel>> GetMuteViewModels()
	{
		CreateMuteList();
		return MuteViewModels;
	}

	TSharedPtr<FFriendViewModel> FindMuteViewModel(FString UserName)
	{
		for (const auto& Friend : MuteViewModels)
		{
			if (Friend->GetName() == UserName)
			{
				return Friend;
			}
		}
		return nullptr;
	}

	void CreateMuteList()
	{
		if (!MuteList.IsValid())
		{
			MuteList = FriendsListFactory->Create(EFriendsDisplayLists::TeamMember);
			MuteList->OnFriendsListUpdated().AddSP(this, &FFriendsChatMarkupServiceImpl::HandleMuteListUpdated);
		}

		if (MuteViewModels.Num() == 0)
		{
			HandleMuteListUpdated();
		}
	}

	void HandleMuteListUpdated()
	{
		MuteViewModels.Empty();
		MuteList->GetFriendList(MuteViewModels);
	}

	void Initialize(bool bInEnableSlahCommands, bool bEnableGlobalChat, bool bAllowTeamChat)
	{
		bEnableSlahCommands = bInEnableSlahCommands;
		if (bEnableSlahCommands)
		{
			if (bEnableGlobalChat)
			{
				CommmonChatTips.Add(MakeShareable(new FChatTip(SharedThis(this), EChatMessageType::Global)));
			}
			CommmonChatTips.Add(MakeShareable(new FChatTip(SharedThis(this), EChatMessageType::Party)));

			if (bAllowTeamChat)
			{
				CommmonChatTips.Add(MakeShareable(new FChatTip(SharedThis(this), EChatMessageType::Team)));
			}

			CommmonChatTips.Add(MakeShareable(new FChatTip(SharedThis(this), EChatMessageType::Whisper)));
			CommmonChatTips.Add(MakeShareable(new FChatActionTip(SharedThis(this), EChatActionType::Reply)));
			CommmonChatTips.Add(MakeShareable(new FChatActionTip(SharedThis(this), EChatActionType::Mute)));
			CommmonChatTips.Add(MakeShareable(new FChatActionTip(SharedThis(this), EChatActionType::UnMute)));

			if (!GamePartyService->ShouldCombineGameChatIntoPartyTab())
			{
				CommmonChatTips.Add(MakeShareable(new FChatTip(SharedThis(this), EChatMessageType::Game)));
			}

			NavigateToWhisperTip = MakeShareable(new FChatActionTip(SharedThis(this), EChatActionType::NaviateToWhisper));
		}

		ProcessedInput = MakeShareable(new FProcessedInput());
	}

	FFriendsChatMarkupServiceImpl(
		const TSharedRef<IChatCommunicationService>& InCommunicationService,
		const TSharedRef<FFriendsNavigationService>& InNavigationService,
		const TSharedRef<IFriendListFactory>& InFriendsListFactory,
		const TSharedRef<FGameAndPartyService>& InGamePartyService,
		const TSharedRef<FFriendsService>& InFriendsService,
		const TSharedRef<FChatDisplayService>& InChatDisplayService
	)
		: CommunicationService(InCommunicationService)
		, NavigationService(InNavigationService)
		, FriendsListFactory(InFriendsListFactory)
		, GamePartyService(InGamePartyService)
		, FriendsService(InFriendsService)
		, ChatDisplayService(InChatDisplayService)
		, bEnableSlahCommands(true)
		, bInvalidEntry(false) {}

private:
	TSharedRef<IChatCommunicationService> CommunicationService;
	TSharedRef<FFriendsNavigationService> NavigationService;
	TSharedRef<IFriendListFactory> FriendsListFactory;
	TSharedRef<FGameAndPartyService> GamePartyService;
	TSharedRef<FFriendsService> FriendsService;
	TSharedRef<FChatDisplayService> ChatDisplayService;
	TArray<TSharedRef<ICustomSlashCommand>> CustomSlashCommands;
	TArray<TSharedRef<ICustomSlashCommand>> TeamCommsCommand;
	TSharedPtr<IFriendList> FriendsList;
	TArray<TSharedPtr<FFriendViewModel>> FriendViewModels;
	TSharedPtr<IFriendList> MuteList;
	TArray<TSharedPtr<FFriendViewModel>> MuteViewModels;
	TArray<TSharedRef<IChatTip>> CommmonChatTips;
	TSharedPtr<IChatTip> NavigateToWhisperTip;
	TArray<TSharedRef<FCustomActionChatTip>> CustomChatTips;
	TArray<TSharedRef<FCustomActionChatTip>> TeamCommsTips;
	FChatInputUpdated ChatInputUpdatedEvent;
	FChatTipSelected ChatTipSelectedEvent;
	FChatTipAvailable ChatTipAvailableEvent;
	FValidatedChatReadyEvent ValidatedChatReadyEvent;
	FSendLiveStreamMessageEvent SendLiveStreamMessageEvent;
	TSharedPtr<FFriendViewModel> RecentFriendViewModel;
	TSharedPtr<FFriendViewModel> MarkupFriendViewModel;
	FString ValidatedInputString;
	TSharedPtr<FProcessedInput> ProcessedInput;
	TArray<TSharedRef<IChatTip>> ChatTipArray;
	int32 SelectedChatIndex;
	bool bEnableSlahCommands;
	bool bInvalidEntry;

	friend FFriendsChatMarkupServiceFactoryImpl;
};

class FFriendsChatMarkupServiceFactoryImpl
	: public IFriendsChatMarkupServiceFactory
{
public:
	virtual TSharedRef<FFriendsChatMarkupService> Create(bool bEnableSlashCommands, bool bEnableGloablChat, bool bAllowTeamChat, const TSharedRef<FChatDisplayService>& ChatDisplayService) override
	{
		TSharedRef<FFriendsChatMarkupServiceImpl> Service = MakeShareable(
			new FFriendsChatMarkupServiceImpl(CommunicationService, NavigationService, FriendsListFactory, GamePartyService, FriendsService, ChatDisplayService));
		Service->Initialize(bEnableSlashCommands, bEnableGloablChat, bAllowTeamChat);
		return Service;
	}

	virtual ~FFriendsChatMarkupServiceFactoryImpl() {}

private:
	FFriendsChatMarkupServiceFactoryImpl(
		const TSharedRef<IChatCommunicationService>& InCommunicationService,
		const TSharedRef<FFriendsNavigationService>& InNavigationService,
		const TSharedRef<IFriendListFactory>& InFriendsListFactory,
		const TSharedRef<FGameAndPartyService>& InGamePartyService,
		const TSharedRef<FFriendsService>& InFriendsService
	)
		: CommunicationService(InCommunicationService)
		, NavigationService(InNavigationService)
		, FriendsListFactory(InFriendsListFactory)
		, GamePartyService(InGamePartyService)
		, FriendsService(InFriendsService) {}

private:
	TSharedRef<IChatCommunicationService> CommunicationService;
	TSharedRef<FFriendsNavigationService> NavigationService;
	TSharedRef<IFriendListFactory> FriendsListFactory;
	TSharedRef<FGameAndPartyService> GamePartyService;
	TSharedRef<FFriendsService> FriendsService;

	friend FFriendsChatMarkupServiceFactoryFactory;
};

TSharedRef<IFriendsChatMarkupServiceFactory> FFriendsChatMarkupServiceFactoryFactory::Create(
	const TSharedRef<IChatCommunicationService>& CommunicationService,
	const TSharedRef<FFriendsNavigationService>& NavigationService,
	const TSharedRef<IFriendListFactory>& FriendsListFactory,
	const TSharedRef<FGameAndPartyService>& GamePartyService,
	const TSharedRef<FFriendsService>& FriendsService)
{
	TSharedRef<FFriendsChatMarkupServiceFactoryImpl> Service = MakeShareable(new FFriendsChatMarkupServiceFactoryImpl(CommunicationService, NavigationService, FriendsListFactory, GamePartyService, FriendsService));
	return Service;
}
#undef LOCTEXT_NAMESPACE
