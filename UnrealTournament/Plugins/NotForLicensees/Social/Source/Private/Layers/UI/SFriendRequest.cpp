// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendRequest.h"
#include "FriendContainerViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SFriendRequestImpl : public SFriendRequest
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendContainerViewModel>& InViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		const FText SearchStringLabel = LOCTEXT("FriendList_SearchLabel", "[Enter Display Name]");

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.VAlign(VAlign_Top)
			[
				SNew(STextBlock)
				.Font(FriendStyle.NormalFontStyle.FontNormal)
				.Text(LOCTEXT("SendFriendRequest", "Send friend request to:"))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.VAlign(VAlign_Top)
			[
				SAssignNew(FriendNameTextBox, SEditableTextBox)
				.Font(FriendStyle.NormalFontStyle.FontNormal)
				.OnTextCommitted(this, &SFriendRequestImpl::HandleFriendEntered)
				.BackgroundColor(FLinearColor::Black)
				.ForegroundColor(FLinearColor::White)
				.HintText(SearchStringLabel)
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			.VAlign(VAlign_Top)
			.HAlign(HAlign_Left)
			[
				SNew(SUniformGridPanel)
				.SlotPadding(FMargin(5, 0))
				.MinDesiredSlotWidth(80)
				+ SUniformGridPanel::Slot(0, 0)
				[
					SNew(SButton)
					.HAlign(HAlign_Center)
					.ButtonStyle(&FriendStyle.SocialListStyle.FriendItemButtonStyle)
					.OnClicked(this, &SFriendRequestImpl::HandleActionButtonClicked, true)
					[
						SNew(STextBlock)
						.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
						.Font(FriendStyle.NormalFontStyle.FontNormal)
						.Text(LOCTEXT("SendFriendRequestSend", "Send"))
					]
				]
				+ SUniformGridPanel::Slot(1, 0)
				[
					SNew(SButton)
					.HAlign(HAlign_Center)
					.ButtonStyle(&FriendStyle.SocialListStyle.FriendItemButtonStyle)
					.OnClicked(this, &SFriendRequestImpl::HandleActionButtonClicked, false)
					[
						SNew(STextBlock)
						.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
						.Font(FriendStyle.NormalFontStyle.FontNormal)
						.Text(LOCTEXT("SendFriendRequestCancel", "Cancel"))
					]
				]
			]
		]);
	}

private:
	FReply HandleActionButtonClicked(bool bPeformAction)
	{
		if (FriendNameTextBox.IsValid())
		{
			if (bPeformAction)
			{
				ViewModel->RequestFriend(FriendNameTextBox->GetText());
			}
			FriendNameTextBox->SetText(FText::GetEmpty());
		}
		return FReply::Handled();
	}

	void HandleFriendEntered(const FText& CommentText, ETextCommit::Type CommitInfo)
	{
		if (CommitInfo == ETextCommit::OnEnter)
		{
			HandleActionButtonClicked(true);
		}
	}

private:
	FSocialStyle FriendStyle;
	TSharedPtr<SEditableTextBox> FriendNameTextBox;
	TSharedPtr<FFriendContainerViewModel> ViewModel;
};

TSharedRef<SFriendRequest> SFriendRequest::New()
{
	return MakeShareable(new SFriendRequestImpl());
}

#undef LOCTEXT_NAMESPACE
