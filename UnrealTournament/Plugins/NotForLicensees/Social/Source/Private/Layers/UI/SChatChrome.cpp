// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatChromeViewModel.h"
#include "SChatChrome.h"
#include "SChatWindow.h"
#include "SChatEntryWidget.h"
#include "SChatChromeTabQuickSettings.h"
#include "SWidgetSwitcher.h"
#include "ChatChromeTabViewModel.h"
#include "ChatViewModel.h"
#include "ChatEntryViewModel.h"
#include "SChatMarkupTips.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE "SChatChrome"

class SChatChromeImpl : public SChatChrome
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FChatChromeViewModel>& InChromeViewModel, const TSharedRef<FFriendsFontStyleService> InFontService) override
	{
		FriendStyle = *InArgs._FriendStyle;
		FontService = InFontService;

		FadeAnimation = FCurveSequence();
		FadeCurve = FadeAnimation.AddCurve(0.f, 0.5f, ECurveEaseFunction::Linear);

		NotificationAnimation = FCurveSequence();
		NotificationCurve = NotificationAnimation.AddCurve(0.f, 0.5f, ECurveEaseFunction::Linear);

		ChromeViewModel = InChromeViewModel;
		ChromeViewModel->OnActiveTabChanged().AddSP(this, &SChatChromeImpl::HandleActiveTabChanged);
		ChromeViewModel->OnVisibleTabsChanged().AddSP(this, &SChatChromeImpl::HandleVisibleTabsChanged);
		ChromeViewModel->OnPlayNotification().AddSP(this, &SChatChromeImpl::HandlePlayNotification);
		ChromeViewModel->OnRegenerateChat().AddSP(this, &SChatChromeImpl::HandleRegenerateChat);
		FChatChromeViewModel* ViewModelPtr = ChromeViewModel.Get();

		TSharedRef<SWidget> HeaderWidget = GenerateHeaderWidget();
		ChatWindowContainer = SNew(SWidgetSwitcher);

		bHasFocus = false;
		bRegenerateTabs = false;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SVerticalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SVerticalBox::Slot()
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Fill)
				[
					SNew(SBorder)
					.Visibility(this, &SChatChromeImpl::GetChatBackgroundVisibility)
					.BorderImage(&FriendStyle.ChatChromeStyle.ChatBackgroundBrush)
					.BorderBackgroundColor(this, &SChatChromeImpl::GetTimedFadeSlateColor)
					.Padding(0)
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Fill)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.VAlign(VAlign_Top)
					.AutoHeight()
					[
						SNew(SBorder)
						.Visibility(this, &SChatChromeImpl::GetHeaderVisibility)
						.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
						.Padding(0)
						[
							HeaderWidget
						]
					]
					+ SVerticalBox::Slot()
					.HAlign(HAlign_Fill)
					.VAlign(VAlign_Fill)
					[
						SNew(SBorder)
						.Visibility(this, &SChatChromeImpl::GetChatWindowVisibility)
						.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
						.Padding(FriendStyle.ChatChromeStyle.ChatWindowPadding)
						[
							ChatWindowContainer.ToSharedRef()
						]
					]
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Fill)
				.VAlign(VAlign_Bottom)
				[
					SNew(SBorder)
					.Visibility(this, &SChatChromeImpl::GetErrorVisibility)
					.BorderImage(&FriendStyle.ChatChromeStyle.ChatEntryBackgroundBrush)
					.BorderBackgroundColor(this, &SChatChromeImpl::GetChatEntryBackgroundColor)
					.VAlign(VAlign_Center)
					.Padding(FriendStyle.ChatChromeStyle.ChatEntryPadding)
					[
						SNew(STextBlock)
						.Text(FText::FromString("Message Over Limit"))
						.TextStyle(&FriendStyle.ChatStyle.TextStyle)
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
						.ColorAndOpacity(FLinearColor::Red)
						.Text(this, &SChatChromeImpl::GetErrorMessage)
					]
				]
			]
			+ SVerticalBox::Slot()
			.Padding(FriendStyle.ChatChromeStyle.ChatWindowToEntryMargin)
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Fill)
				.AutoWidth()
				[
					SNew(SBorder)
					.BorderImage(&FriendStyle.ChatChromeStyle.ChannelBackgroundBrush)
					.VAlign(VAlign_Center)
					.Padding(FriendStyle.ChatChromeStyle.ChatChannelPadding)
					[
						SNew(STextBlock)
						.Visibility(this, &SChatChromeImpl::GetOutgoingChannelVisibility)
						.TextStyle(&FriendStyle.ChatStyle.TextStyle)
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
						.ColorAndOpacity(this, &SChatChromeImpl::GetOutgoingChannelColor)
						.Text(this, &SChatChromeImpl::GetOutgoingChannelText)
					]
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.AutoWidth()
				[
					SNew(SSpacer)
					.Size(FVector2D(2, 0))
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SAssignNew(MarkupTipMenuAnchor, SMenuAnchor)
						.Placement(EMenuPlacement::MenuPlacement_AboveAnchor)
						.MenuContent
						(
							SNew(SBorder)
							.BorderImage(FCoreStyle::Get().GetBrush("NoBorder"))
							.Padding(0)
							[
								SNew(SChatMarkupTips, ChromeViewModel->GetChatTipViewModel(), InFontService)
								.MarkupStyle(&FriendStyle.ChatMarkupStyle)
							]
						)
					]
					+ SOverlay::Slot()
					[
						SNew(SBorder)
						.BorderImage(&FriendStyle.ChatChromeStyle.ChatEntryBackgroundBrush)
						.BorderBackgroundColor(this, &SChatChromeImpl::GetChatEntryBackgroundColor)
						.VAlign(VAlign_Center)
						.Padding(FriendStyle.ChatChromeStyle.ChatEntryPadding)
						[
							SNew(SChatEntryWidget, ChromeViewModel->GetChatEntryViewModel(), InFontService)
							.FriendStyle(&FriendStyle)
						]
					]
				]
			]
		]);

		RegenerateTabs(false);

		HandleActiveTabChanged();

		ViewModelPtr->OnChatTipAvailable().AddSP(this, &SChatChromeImpl::HandleChatTipAvailable);
	}

	void HandleChatTipAvailable(bool IsAvailable)
	{
		if (!PLATFORM_PS4)
		{
			MarkupTipMenuAnchor->SetIsOpen(IsAvailable, false);
		}
	}

	virtual void HandleWindowActivated() override {}

	TSharedRef<SWidget> GenerateHeaderWidget()
	{
		return SNew(SHorizontalBox)
			.Visibility(EVisibility::SelfHitTestInvisible)
			+ SHorizontalBox::Slot()
			[
				SAssignNew(TabContainer, SHorizontalBox)
			];
	}

	void HandleVisibleTabsChanged() {}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SUserWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

		if (bRegenerateTabs)
		{
			bRegenerateTabs = false;
			RegenerateTabs(true);
		}

		if (bHasFocus)
		{
			if (!IsHovered() && !HasFocusedDescendants())
			{
				SetMinimized(true);
			}
		}
		else if (HasFocusedDescendants())
		{
			SetMinimized(false);
		}

		if (NotificationAnimation.IsAtEnd())
		{
			NotificationAnimation.PlayReverse(this->AsShared());
		}
	}

private:
	void HandlePlayNotification(EChatMessageType::Type MessageType)
	{
		if (!NotificationAnimation.IsPlaying())
		{
			switch (MessageType)
			{
			case EChatMessageType::Global:
				NotificationTint = FriendStyle.ChatStyle.GlobalChatColor;
				break;
			case EChatMessageType::Party:
				NotificationTint = FriendStyle.ChatStyle.PartyChatColor;
				break;
			case EChatMessageType::Whisper:
				NotificationTint = FriendStyle.ChatStyle.WhisperChatColor;
				break;
			default:
				NotificationTint = FriendStyle.ChatStyle.GameChatColor;
			}

			NotificationAnimation.Play(this->AsShared());
		}
	}

	void HandleRegenerateChat()
	{
		bRegenerateTabs = true;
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

	FReply OnTabClicked(TWeakPtr<FChatChromeTabViewModel> TabPtr)
	{
		TSharedPtr<FChatChromeTabViewModel> Tab = TabPtr.Pin();
		if (Tab.IsValid())
		{
			ChromeViewModel->ActivateTab(Tab.ToSharedRef(), true);
		}
		return FReply::Handled();
	}

	FSlateColor GetTabBackgroundColor(TWeakPtr<FChatChromeTabViewModel> TabPtr) const
	{
		if (!FadeAnimation.IsPlaying() && ChromeViewModel->IsChatMinimized())
		{
			return FLinearColor::Transparent;
		}

		FLinearColor TabColor = FriendStyle.ChatChromeStyle.NoneActiveTabColor;
		TSharedPtr<FChatChromeTabViewModel> Tab = TabPtr.Pin();
		if (Tab.IsValid())
		{
			if (Tab == ChromeViewModel->GetActiveTab() || Tab->HasPendingMessages())
			{
				EChatMessageType::Type Channel = Tab->GetTabID();
				switch (Channel)
				{
				case EChatMessageType::Global:
					TabColor = FriendStyle.ChatStyle.GlobalChatColor;
					break;
				case EChatMessageType::Party:
					TabColor = FriendStyle.ChatStyle.PartyChatColor;
					break;
				case EChatMessageType::Team:
					TabColor = FriendStyle.ChatStyle.TeamChatColor;
					break;
				case EChatMessageType::Whisper:
					TabColor = FriendStyle.ChatStyle.WhisperChatColor;
					break;
				default:
					TabColor = FriendStyle.ChatStyle.GameChatColor;
				}
			}

			if (Tab->HasPendingMessages())
			{
				if (NotificationAnimation.IsPlaying())
				{
					float Tint = 0.5f * NotificationAnimation.GetLerp();
					TabColor *= FLinearColor(Tint, Tint, Tint, 1);
				}
				else
				{
					TabColor *= FLinearColor(0.2f, 0.2f, 0.2f, 1);
				}
			}
		}
		if (FadeAnimation.IsPlaying())
		{
			TabColor = TabColor.CopyWithNewOpacity(FadeAnimation.GetLerp() * TabColor.A);
		}
		return TabColor;
	}

	FSlateColor GetTabFontColor(TWeakPtr<FChatChromeTabViewModel> TabPtr) const
	{
		if (!FadeAnimation.IsPlaying() && ChromeViewModel->IsChatMinimized())
		{
			return FLinearColor::Transparent;
		}

		FLinearColor FontColor = FriendStyle.ChatChromeStyle.TabFontColorInverted;
		TSharedPtr<FChatChromeTabViewModel> Tab = TabPtr.Pin();
		if (Tab.IsValid() && Tab == ChromeViewModel->GetActiveTab())
		{
			FontColor = FriendStyle.ChatChromeStyle.TabFontColor;
		}

		if (FadeAnimation.IsPlaying())
		{
			FontColor = FontColor.CopyWithNewOpacity(FadeAnimation.GetLerp() * FontColor.A);
		}

		return FontColor;
	}

	EVisibility GetTabVisibility(TWeakPtr<FChatChromeTabViewModel> TabPtr) const
	{
		TSharedPtr<FChatChromeTabViewModel> Tab = TabPtr.Pin();
		if (Tab.IsValid() && Tab->IsTabVisible())
		{
			return EVisibility::Visible;
		}
		return EVisibility::Collapsed;
	}

	void RegenerateTabs(bool bForceCreateChatWindows)
	{
		if (bForceCreateChatWindows)
		{
			for (const TSharedRef<FChatChromeTabViewModel>& Tab : ChromeViewModel->GetAllTabs())
			{
				TSharedPtr<SChatWindow> ChatWindow = *ChatWindows.Find(Tab);
				if (ChatWindow.IsValid())
				{
					ChatWindowContainer->RemoveSlot(ChatWindow.ToSharedRef());
				}
			}

			ChatWindows.Empty();
		}

		TabContainer->ClearChildren();

		for (const TSharedRef<FChatChromeTabViewModel>& Tab : ChromeViewModel->GetAllTabs())
		{
			TSharedRef<SButton> TabButton = SNew(SButton)
				.ButtonStyle(FCoreStyle::Get(), "NoBorder")
				.OnClicked(this, &SChatChromeImpl::OnTabClicked, TWeakPtr<FChatChromeTabViewModel>(Tab))
				.VAlign(VAlign_Center)
				.ContentPadding(0)
				[
					SNew(SBox)
					.WidthOverride(FriendStyle.ChatChromeStyle.TabWidth)
					.Visibility(this, &SChatChromeImpl::GetTabVisibility, TWeakPtr<FChatChromeTabViewModel>(Tab))
					[
						SNew(SBorder)
						.HAlign(HAlign_Center)
						.BorderImage(&FriendStyle.ChatChromeStyle.TabBackgroundBrush)
						.BorderBackgroundColor(this, &SChatChromeImpl::GetTabBackgroundColor, TWeakPtr<FChatChromeTabViewModel>(Tab))
						.Padding(FriendStyle.ChatChromeStyle.TabPadding)
						[
							SNew(STextBlock)
							.TextStyle(&FriendStyle.ChatStyle.TextStyle)
							.ColorAndOpacity(this, &SChatChromeImpl::GetTabFontColor, TWeakPtr<FChatChromeTabViewModel>(Tab))
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
							.Text(Tab->GetTabText())
						]
					]
				];

			TSharedPtr<SBox> QuickSettingsContainer = SNew(SBox);

			TabContainer->AddSlot()
			            .AutoWidth()
			            .HAlign(HAlign_Left)
			            .Padding(0)
			[
				TabButton
			];

			if (!ChatWindows.Contains(Tab))
			{
				TSharedRef<SChatWindow> ChatWindow = SNew(SChatWindow, Tab->GetChatViewModel().ToSharedRef(), FontService.ToSharedRef())
					.FriendStyle(&FriendStyle);

				ChatWindow->SetVisibility(EVisibility::SelfHitTestInvisible);

				ChatWindowContainer->AddSlot()
				[
					ChatWindow
				];
				ChatWindows.Add(Tab, ChatWindow);
			}
		}
	}

	EVisibility GetOutgoingChannelVisibility() const
	{
		return ChromeViewModel->GetOutgoingChannelVisibility();
	}

	EVisibility GetChatBackgroundVisibility() const
	{
		return ChromeViewModel->HasValidChat() && (FadeAnimation.IsPlaying() || !ChromeViewModel->IsChatMinimized()) ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility GetHeaderVisibility() const
	{
		return ChromeViewModel->HasValidChat() && (FadeAnimation.IsPlaying() || !ChromeViewModel->IsChatMinimized()) ? EVisibility::Visible : EVisibility::Hidden;
	}

	EVisibility GetChatWindowVisibility() const
	{
		return FadeAnimation.IsPlaying() || !ChromeViewModel->IsChatMinimized() ? EVisibility::Visible : EVisibility::HitTestInvisible;
	}

	EVisibility GetErrorVisibility() const
	{
		return ChromeViewModel->GetChatEntryViewModel()->GetErrorText().IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible;
	}

	FText GetErrorMessage() const
	{
		return ChromeViewModel->GetChatEntryViewModel()->GetErrorText();
	}

	void SetMinimized(bool bIsMinimized)
	{
		if (!ChromeViewModel->IsMinimizeEnabled())
		{
			return;
		}

		bHasFocus = !bIsMinimized;

		if (bHasFocus)
		{
			FadeAnimation.Play(this->AsShared());
		}
		else
		{
			FadeAnimation.PlayReverse(this->AsShared());
		}

		ChromeViewModel->SetChatMinimized(bIsMinimized);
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

	FSlateColor GetChatEntryBackgroundColor() const
	{
		FLinearColor BackgroundColor = FriendStyle.ChatChromeStyle.ChatEntryBackgroundColor;

		if (ChromeViewModel->IsChatMinimized() && ChromeViewModel->HasPendingMessages())
		{
			if (NotificationAnimation.IsPlaying())
			{
				float Tint = 0.5f * NotificationAnimation.GetLerp();
				BackgroundColor = NotificationTint * FLinearColor(Tint, Tint, Tint, 1);
			}
			else
			{
				BackgroundColor = NotificationTint * FLinearColor(0.2f, 0.2, 0.2f, 1);
			}
		}
		return BackgroundColor;
	}

	EVisibility GetMinimizeVisibility() const
	{
		return (!ChromeViewModel->IsMinimizeEnabled() || ChromeViewModel->IsChatMinimized()) ? EVisibility::Collapsed : EVisibility::Visible;
	}

	FSlateColor GetTimedFadeSlateColor() const
	{
		FLinearColor BackgroundColor = FriendStyle.ChatChromeStyle.ChatBackgroundColor;

		if (FadeAnimation.IsPlaying())
		{
			BackgroundColor = BackgroundColor.CopyWithNewOpacity(FadeAnimation.GetLerp() * BackgroundColor.A);
		}

		return BackgroundColor;
	}

private:
	TSharedPtr<SMenuAnchor> ActionMenu;

	TSharedPtr<FFriendsFontStyleService> FontService;

	TSharedPtr<FChatChromeViewModel> ChromeViewModel;
	TSharedPtr<SHorizontalBox> TabContainer;
	TSharedPtr<SVerticalBox> VerticalTabContainer;
	TSharedPtr<SMenuAnchor> MarkupTipMenuAnchor;

	TSharedPtr<SWidgetSwitcher> ChatWindowContainer;
	SHorizontalBox::FSlot* VerticalTabBox;

	TMap<TSharedPtr<FChatChromeTabViewModel>, TSharedPtr<SChatWindow>> ChatWindows;
	FSocialStyle FriendStyle;

	FCurveSequence FadeAnimation;
	FCurveSequence NotificationAnimation;
	FCurveHandle FadeCurve;
	FCurveHandle NotificationCurve;
	FLinearColor NotificationTint;
	bool bHasFocus;
	bool bRegenerateTabs;
};

TSharedRef<SChatChrome> SChatChrome::New()
{
	return MakeShareable(new SChatChromeImpl());
}

#undef LOCTEXT_NAMESPACE
