// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsFontStyleService.h"
#include "SChatWindow.h"
#include "ChatViewModel.h"
#include "ChatItemViewModel.h"
#include "SScrollBox.h"
#include "SFriendsList.h"
#include "SFriendActions.h"
#include "SChatEntryWidget.h"
#include "ChatTextLayoutMarshaller.h"
#include "TextDecorators.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE "SChatWindow"

class SChatWindowImpl : public SChatWindow
{
public:
	~SChatWindowImpl()
	{
		if (RichTextMarshaller.IsValid())
		{
			RichTextMarshaller->ClearLines();
			RichTextMarshaller->ClearOwningWidget();
			RichTextMarshaller.Reset();
		}
	}

	void Construct(const FArguments& InArgs, const TSharedRef<FChatViewModel>& InViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService)
	{
		FontService = InFontService;
		LastMessageIndex = 0;
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		FChatViewModel* ViewModelPtr = ViewModel.Get();
		ViewModel->OnChatListUpdated().AddSP(this, &SChatWindowImpl::RefreshChatList);
		FontService->OnUserFontChanged().AddSP(this, &SChatWindowImpl::SettingsChanged);
		ViewModel->OnSettingsChangedEvent().AddSP(this, &SChatWindowImpl::SettingsChanged);
		ViewModel->OnScrollToEnd().AddSP(this, &SChatWindowImpl::ScrollToEnd);
		ViewModel->OnPageKeyEvent().AddSP(this, &SChatWindowImpl::HandlePageUpEvent);
		ViewModel->OnClearMessagesEvent().AddSP(this, &SChatWindowImpl::ClearMessages);
		bUserHasScrolled = false;

		OnHyperlinkClicked = FSlateHyperlinkRun::FOnClick::CreateSP(SharedThis(this), &SChatWindowImpl::HandleNameClicked);

		ExternalScrollbar = SNew(SScrollBar)
			.Orientation(Orient_Vertical)
			.Thickness(FVector2D(4, 4))
			.Style(&FriendStyle.ScrollBarStyle)
			.AlwaysShowScrollbar(false);

		HorizontalScrollbar = SNew(SScrollBar)
			.Orientation(Orient_Horizontal)
			.AlwaysShowScrollbar(false);

		ExternalScrollbar->SetVisibility(TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateSP(this, &SChatWindowImpl::GetScrollbarVisibilty)));
		HorizontalScrollbar->SetVisibility(EVisibility::Collapsed);

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			.VAlign(VAlign_Bottom)
			.Expose(ChatSlot)
			+ SOverlay::Slot()
			.VAlign(VAlign_Bottom)
			[
				SAssignNew(MenuAnchor, SMenuAnchor)
				.Placement(EMenuPlacement::MenuPlacement_CenteredAboveAnchor)
			]
		]);

		CreateChatWidget();
	}

	virtual void HandleWindowActivated() override
	{
		ViewModel->ChatWindowActivated();
	}

	virtual void HandleWindowDeactivated() override
	{
		ViewModel->SetIsActive(false);
	}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SUserWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
		int32 NewWindowWidth = FMath::FloorToInt(AllottedGeometry.GetLocalSize().X);
		if (NewWindowWidth != WindowWidth)
		{
			WindowWidth = NewWindowWidth;
		}

		if (!bUserHasScrolled && ExternalScrollbar->DistanceFromBottom() > 0)
		{
			RichText->GoTo(ETextLocation::EndOfDocument);
			RichText->GoTo(ETextLocation::BeginningOfLine);
		}
	}

private:
	bool HasMenuOptions() const
	{
		return true;
	}

	void SettingsChanged()
	{
		CreateChatWidget();
	}

	void HandleChatMessageCommitted()
	{
		if (RichText.IsValid())
		{
			ScrollToEnd();
		}
	}

	void HandleChatListGotFocus() {}

	void ClearMessages()
	{
		RichTextMarshaller->ClearLines();
		RichTextMarshaller->ClearOwningWidget();
		RichTextMarshaller.Reset();
		CreateChatWidget();
	}

	void RefreshChatList()
	{
		TArray<TSharedRef<FChatItemViewModel>> Messages = ViewModel->GetMessages();
		for (; LastMessageIndex < Messages.Num(); ++LastMessageIndex)
		{
			TSharedRef<FChatItemViewModel> ChatItem = Messages[LastMessageIndex];

			bool bGroupText = false;

			if (bGroupText &&
				ChatItem->GetMessageType() == EChatMessageType::Whisper &&
				!ViewModel->IsInGameUI() && LastMessage.IsValid() &&
				LastMessage->GetMessageType() == ChatItem->GetMessageType() &&
				LastMessage->IsFromSelf() == ChatItem->IsFromSelf() &&
				LastMessage->GetSenderID().IsValid() && ChatItem->GetSenderID().IsValid() &&
				*LastMessage->GetSenderID() == *ChatItem->GetSenderID() &&
				LastMessage->GetRecipientID().IsValid() && ChatItem->GetRecipientID().IsValid() &&
				*LastMessage->GetRecipientID() == *ChatItem->GetRecipientID() &&
				(ChatItem->GetMessageTime() - LastMessage->GetMessageTime()).GetDuration() <= FTimespan::FromMinutes(1.0))
			{
				RichTextMarshaller->AppendMessage(ChatItem, true);
			}
			else
			{
				RichTextMarshaller->AppendLineBreak();
				RichTextMarshaller->AppendMessage(ChatItem, false);
			}
			LastMessage = ChatItem;
		}

		if (RichText.IsValid())
		{
			if (!bUserHasScrolled || ExternalScrollbar->DistanceFromBottom() == 0)
			{
				ScrollToEnd();
			}
		}
	}

	void HandleNameClicked(const FSlateHyperlinkRun::FMetadata& Metadata)
	{
		const FString* UsernameString = Metadata.Find(TEXT("Username"));
		const FString* UniqueIDString = Metadata.Find(TEXT("uid"));

		if (UsernameString && UniqueIDString)
		{
			FText Username = FText::FromString(*UsernameString);
			const TSharedRef<FFriendViewModel> FriendViewModel = ViewModel->GetFriendViewModel(*UniqueIDString, Username).ToSharedRef();

			bool DisplayChatOption = ViewModel->DisplayChatOption(FriendViewModel);

			TSharedRef<SBorder> ActionBorder = SNew(SBorder)
				.BorderImage(&FriendStyle.ChatStyle.ChatMenuBackgroundBrush)
				.BorderBackgroundColor(FLinearColor::Black)
				.Padding(0)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FriendStyle.ChatStyle.FriendActionHeaderPadding)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.HAlign(HAlign_Left)
						[
							SNew(STextBlock)
							.TextStyle(&FriendStyle.ChatStyle.TextStyle)
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
							.Text(FText::FromString(*UsernameString))
						]
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.ChatStyle.FriendActionStatusMargin)
						.AutoWidth()
						.VAlign(VAlign_Center)
						.HAlign(HAlign_Left)
						[
							SNew(SImage)
							.Image(this, &SChatWindowImpl::GetStatusBrush, FriendViewModel->GetOnlineStatus())
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SSeparator)
						.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
						.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
					]
					+ SVerticalBox::Slot()
					[
						SNew(SFriendActions, FriendViewModel, FontService.ToSharedRef())
						.FriendStyle(&FriendStyle)
						.FromChat(true)
						.DisplayChatOption(DisplayChatOption)
					]
				];

			MenuAnchor->SetMenuContent(ActionBorder);
			MenuAnchor->SetIsOpen(true);
		}
	}

	const FSlateBrush* GetStatusBrush(EOnlinePresenceState::Type PresenceType) const
	{
		switch (PresenceType)
		{
		case EOnlinePresenceState::Away:
		case EOnlinePresenceState::ExtendedAway:
			return &FriendStyle.SocialListStyle.AwayBrush;
		case EOnlinePresenceState::Chat:
		case EOnlinePresenceState::DoNotDisturb:
		case EOnlinePresenceState::Online:
			return &FriendStyle.SocialListStyle.OnlineBrush;
		case EOnlinePresenceState::Offline:
		default:
			return &FriendStyle.SocialListStyle.OfflineBrush;
		};
	}

	EVisibility GetScrollbarVisibilty() const
	{
		return ViewModel->IsChatMinimized() ? EVisibility::Hidden : EVisibility::Visible;
	}

	EVisibility GetChatListVisibility() const
	{
		return ViewModel->IsChatMinimized() ? EVisibility::HitTestInvisible : EVisibility::Visible;
	}

	float GetChatWrapWidth() const
	{
		return FMath::Max(WindowWidth - 40, 0.0f);
	}

	FSlateColor GetOutgoingChannelTextColor() const
	{
		EChatMessageType::Type Channel = ViewModel->GetOutgoingChatChannel();
		switch (Channel)
		{
		case EChatMessageType::Global:
			return FriendStyle.ChatStyle.GlobalChatColor;
		case EChatMessageType::Party:
			return FriendStyle.ChatStyle.PartyChatColor;
		case EChatMessageType::Team:
			return FriendStyle.ChatStyle.TeamChatColor;
		case EChatMessageType::Whisper:
			return FriendStyle.ChatStyle.WhisperChatColor;
		default:
			return FriendStyle.ChatStyle.GameChatColor;
		}
	}

	void ScrollToEnd()
	{
		bUserHasScrolled = false;
	}

	void HandlePageUpEvent(bool bPageUp)
	{
		RichText->GoTo(bPageUp ? ETextLocation::PreviousPage : ETextLocation::NextPage);
	}

private:
	void CreateChatWidget()
	{
		ChatSlot->DetachWidget();
		RichText.Reset();

		if (!RichTextMarshaller.IsValid())
		{
			RichTextMarshaller = ViewModel->GetRichTextMarshaller(&FriendStyle, FontService);
			RichTextMarshaller->AddUserNameHyperlinkDecorator(FHyperlinkDecorator::Create(TEXT("UserName"), OnHyperlinkClicked));
		}
		else
		{
			RichTextMarshaller->SetShowTimeStamp(ViewModel->ShowTimeStamp());
			if (ViewModel->ShowTimeStamp())
			{
				RichTextMarshaller->SetTimeStampMeasure(ViewModel->GetTimeStampMeasure(FontService));
			}
		}

		ChatSlot->AttachWidget(
			SAssignNew(RichText, SMultiLineEditableTextBox)
			.CreateSlateTextLayout(this, &SChatWindowImpl::OnCreateCustomLayout)
			.OnVScrollBarUserScrolled(this, &SChatWindowImpl::OnUserScrolled)
			.Visibility(EVisibility::SelfHitTestInvisible)
			.Style(&FriendStyle.ChatStyle.ChatDisplayTextStyle)
			.WrapTextAt(this, &SChatWindowImpl::GetChatWrapWidth)
			.Marshaller(RichTextMarshaller.ToSharedRef())
			.IsReadOnly(true)
			.HScrollBar(HorizontalScrollbar)
			.VScrollBar(ExternalScrollbar)
			.TextFlowDirection(ETextFlowDirection::LeftToRight)
		);

		RichTextMarshaller->SetOwningWidget(RichText.ToSharedRef());
		RefreshChatList();
		ScrollToEnd();
	}

	void OnUserScrolled(float ScrollOffset)
	{
		bUserHasScrolled = ScrollOffset < 1;
		ViewModel->SetInteracted();
	}

	TSharedRef<FSlateTextLayout> OnCreateCustomLayout(FTextBlockStyle InDefaultTextStyle)
	{
		return ViewModel->GetCustomLayout(InDefaultTextStyle, RichText.ToSharedRef(), RichTextMarshaller.ToSharedRef());
	}

	TSharedPtr<FChatTextLayoutMarshaller> RichTextMarshaller;

	TSharedPtr<SMultiLineEditableTextBox> RichText;

	int32 LastMessageIndex;

	TSharedPtr<FChatItemViewModel> LastMessage;

	TSharedPtr<SScrollBar> ExternalScrollbar;
	TSharedPtr<SScrollBar> HorizontalScrollbar;

	TSharedPtr<FChatViewModel> ViewModel;

	FSocialStyle FriendStyle;

	bool bUserHasScrolled;

	float WindowWidth;

	FSlateHyperlinkRun::FOnClick OnHyperlinkClicked;

	TSharedPtr<SMenuAnchor> MenuAnchor;
	TSharedPtr<FFriendsFontStyleService> FontService;

	SOverlay::FOverlaySlot* ChatSlot;
};

TSharedRef<SChatWindow> SChatWindow::New()
{
	return MakeShareable(new SChatWindowImpl());
}

#undef LOCTEXT_NAMESPACE
