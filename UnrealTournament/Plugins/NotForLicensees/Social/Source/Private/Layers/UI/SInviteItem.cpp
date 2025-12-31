// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SInviteItem.h"
#include "SFriendsToolTip.h"
#include "SFriendsList.h"
#include "FriendViewModel.h"

#define LOCTEXT_NAMESPACE "SInviteItem"

class SInviteItemImpl : public SInviteItem
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendViewModel>& InViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;

		ViewModel = InViewModel;
		FFriendViewModel* ViewModelPtr = this->ViewModel.Get();

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Top)
			.HAlign(HAlign_Left)
			.Padding(10, 10)
			.AutoWidth()
			[
				SNew(SImage)
				.Image(this, &SInviteItemImpl::GetPresenceBrush)
			]
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Fill)
			.HAlign(HAlign_Fill)
			.Padding(0, 13, 0, 10)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Top)
				[
					SNew(STextBlock)
					.Font(FriendStyle.NormalFontStyle.FontNormalBold)
					.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
					.Text(FText::FromString(ViewModel->GetName()))
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Right)
				.VAlign(VAlign_Bottom)
				.Padding(0, 25, 0, 0)
				[
					SAssignNew(OptionContainer, SUniformGridPanel)
					.SlotPadding(FMargin(5.0f, 0.0f))
					.MinDesiredSlotWidth(100.0f)
					.MinDesiredSlotHeight(30.0f)
				]
			]
		]);

		CreateOptions();
	}

private:
	const FSlateBrush* GetPresenceBrush() const
	{
		return ViewModel->GetPresenceBrush();
	}

	void CreateOptions()
	{
		TArray<EFriendActionType::Type> Actions;
		ViewModel->EnumerateActions(Actions);

		for (const auto& FriendAction : Actions)
		{
			TSharedPtr<SButton> Button;
			OptionContainer->AddSlot(OptionContainer->GetChildren()->Num(), 0)
			[
				SAssignNew(Button, SButton)
				.ToolTip(FriendAction == EFriendActionType::JoinGame ? CreateJoingGameToolTip() : NULL)
				.IsEnabled(this, &SInviteItemImpl::IsActionEnabled, FriendAction)
				.OnClicked(this, &SInviteItemImpl::PerformAction, FriendAction)
				.ButtonStyle(&FriendStyle.SocialListStyle.FriendListActionButtonStyle)
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Center)
				.Cursor(EMouseCursor::Hand)
				[
					SNew(STextBlock)
					.ColorAndOpacity(FSlateColor::UseForeground())
					.Font(FriendStyle.NormalFontStyle.FontSmallBold)
					.Text(EFriendActionType::ToText(FriendAction))
				]
			];
		}
	}

	FSlateColor GetForegroundWhenHovered(TWeakPtr<SButton> WidgetInQuestionPtr) const
	{
		const TSharedPtr<SButton> WidgetInQuestion = WidgetInQuestionPtr.Pin();
		const bool IsDisabled = WidgetInQuestion.IsValid() && !WidgetInQuestion->IsEnabled();
		const bool IsHovered = WidgetInQuestion.IsValid() && WidgetInQuestion->IsHovered();

		if (IsDisabled)
		{
			return FLinearColor::Black;
		}

		return FLinearColor::White;
	}

	FReply PerformAction(EFriendActionType::Type FriendAction)
	{
		ViewModel->PerformAction(FriendAction);
		return FReply::Handled();
	}

	bool IsActionEnabled(EFriendActionType::Type FriendAction) const
	{
		return ViewModel->CanPerformAction(FriendAction);
	}

	TSharedPtr<SToolTip> CreateJoingGameToolTip()
	{
		if (!ViewModel->CanPerformAction(EFriendActionType::JoinGame))
		{
			return SNew(SFriendsToolTip)
				.DisplayText(ViewModel->GetJoinGameDisallowReason())
				.BackgroundImage(&FriendStyle.SocialListStyle.FriendsContainerBackground);
		}
		return nullptr;
	}

private:
	FSocialStyle FriendStyle;
	TSharedPtr<SUniformGridPanel> OptionContainer;
	TSharedPtr<FFriendViewModel> ViewModel;
};

TSharedRef<SInviteItem> SInviteItem::New()
{
	return MakeShareable(new SInviteItemImpl());
}

#undef LOCTEXT_NAMESPACE
