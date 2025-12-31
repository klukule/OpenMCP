// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatChromeViewModel.h"
#include "SInGameChat.h"
#include "SChatWindow.h"
#include "SChatEntryWidget.h"
#include "SWidgetSwitcher.h"
#include "ChatChromeTabViewModel.h"
#include "ChatViewModel.h"
#include "ChatEntryViewModel.h"
#include "FriendsFontStyleService.h"
#include "SChatMarkupTips.h"

#define LOCTEXT_NAMESPACE "SInGameChat"

class SInGameChatImpl : public SInGameChat
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FChatChromeViewModel>& InChromeViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService) override
	{
		FriendStyle = *InArgs._FriendStyle;
		TipVisibility = EVisibility::Collapsed;
		FontService = InFontService;

		FadeAnimation = FCurveSequence();
		FadeCurve = FadeAnimation.AddCurve(0.f, 0.5f, ECurveEaseFunction::Linear);

		ChromeViewModel = InChromeViewModel;
		ChromeViewModel->OnActiveTabChanged().AddSP(this, &SInGameChatImpl::HandleActiveTabChanged);
		ChatWindowContainer = SNew(SWidgetSwitcher);
		static const FText EntryHint = LOCTEXT("InGameChat", "Press tab to cycle channels");

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				.VAlign(VAlign_Fill)
				[
					ChatWindowContainer.ToSharedRef()
				]
				+ SOverlay::Slot()
				.VAlign(VAlign_Bottom)
				.Padding(FMargin(40, 0))
				[
					SNew(SBorder)
					.Visibility(this, &SInGameChatImpl::GetChatTipVisibility)
					.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
					.Padding(0)
					[
						SNew(SChatMarkupTips, ChromeViewModel->GetChatTipViewModel(), InFontService)
						.MarkupStyle(&FriendStyle.ChatMarkupStyle)
					]
				]
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				.Visibility(this, &SInGameChatImpl::GetChatEntryVisibility)
				+ SHorizontalBox::Slot()
				.Padding(FMargin(0, 0, 5, 0))
				.AutoWidth()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.TextStyle(&FriendStyle.ChatStyle.TextStyle)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
					.ColorAndOpacity(this, &SInGameChatImpl::GetOutgoingChannelColor)
					.Text(this, &SInGameChatImpl::GetOutgoingChannelText)
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				[
					SNew(SChatEntryWidget, ChromeViewModel->GetChatEntryViewModel(), FontService.ToSharedRef())
					.FriendStyle(&FriendStyle)
					.HintText(EntryHint)
				]
			]
		]);

		RegenerateTabs();

		HandleActiveTabChanged();
		ChromeViewModel->OnChatTipAvailable().AddSP(this, &SInGameChatImpl::HandleChatTipAvailable);
	}

	void HandleChatTipAvailable(bool IsAvailable)
	{
		if (!PLATFORM_PS4)
		{
			TipVisibility = IsAvailable ? EVisibility::Visible : EVisibility::Collapsed;
		}
	}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SUserWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

		if (!ChromeViewModel->IsChatMinimized())
		{
			if (IsHovered() || HasKeyboardFocus() || HasFocusedDescendants())
			{
				if (FadeAnimation.IsInReverse())
				{
					FadeAnimation.Reverse();
				}
				else if (FadeCurve.GetLerp() == 0.0f)
				{
					FadeAnimation.Play(this->AsShared());
				}
			}
			else
			{
				if (FadeCurve.GetLerp() == 1.0f)
				{
					FadeAnimation.PlayReverse(this->AsShared());
				}
			}
		}
	}

private:
	void RegenerateTabs()
	{
		for (const TSharedRef<FChatChromeTabViewModel>& Tab : ChromeViewModel->GetAllTabs())
		{
			if (!ChatWindows.Contains(Tab))
			{
				TSharedRef<SChatWindow> ChatWindow = SNew(SChatWindow, Tab->GetChatViewModel().ToSharedRef(), FontService.ToSharedRef())
					.FriendStyle(&FriendStyle);

				ChatWindow->SetVisibility(EVisibility::HitTestInvisible);

				ChatWindowContainer->AddSlot()
				[
					ChatWindow
				];
				ChatWindows.Add(Tab, ChatWindow);
			}
		}
	}

	void HandleActiveTabChanged()
	{
		if (ChromeViewModel.IsValid())
		{
			TSharedPtr<FChatChromeTabViewModel> Tab = ChromeViewModel->GetActiveTab();
			if (Tab.IsValid())
			{
				TSharedPtr<SChatWindow> ChatWindow = *ChatWindows.Find(Tab);
				if (ChatWindow.IsValid())
				{
					ChatWindowContainer->SetActiveWidget(ChatWindow.ToSharedRef());
					ChatWindow->HandleWindowActivated();
				}
			}
		}
	}

	FText GetOutgoingChannelText() const
	{
		return ChromeViewModel->GetOutgoingChannelText();
	}

	FSlateColor GetOutgoingChannelColor() const
	{
		switch (ChromeViewModel->GetOutgoingChannel())
		{
		case EChatMessageType::Whisper: return FriendStyle.ChatStyle.WhisperChatColor;
		case EChatMessageType::Global: return FriendStyle.ChatStyle.GlobalChatColor;
		case EChatMessageType::Party: return FriendStyle.ChatStyle.PartyChatColor;
		case EChatMessageType::Game: return FriendStyle.ChatStyle.GameChatColor;
		case EChatMessageType::Team: return FriendStyle.ChatStyle.TeamChatColor;
		default:
			return FriendStyle.ChatStyle.DefaultChatColor;
		}
	}

	EVisibility GetChatEntryVisibility() const
	{
		return ChromeViewModel->GetChatEntryVisibility();
	}

	EVisibility GetChatTipVisibility() const
	{
		return TipVisibility;
	}

	FSlateColor GetTimedFadeSlateColor() const
	{
		return FLinearColor(1, 1, 1, FadeCurve.GetLerp());
	}

	EVisibility TipVisibility;

	TSharedPtr<FFriendsFontStyleService> FontService;

	TSharedPtr<FChatChromeViewModel> ChromeViewModel;
	TSharedPtr<SWidgetSwitcher> ChatWindowContainer;

	TMap<TSharedPtr<FChatChromeTabViewModel>, TSharedPtr<SChatWindow>> ChatWindows;
	FSocialStyle FriendStyle;
	EChatOrientationType::Type ChatOrientation;

	FCurveSequence FadeAnimation;
	FCurveHandle FadeCurve;
};

TSharedRef<SInGameChat> SInGameChat::New()
{
	return MakeShareable(new SInGameChatImpl());
}

#undef LOCTEXT_NAMESPACE
