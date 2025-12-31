// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SClanDetails.h"
#include "ClanInfoViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SClanDetailsImpl : public SClanDetails
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FClanInfoViewModel>& InViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		FClanInfoViewModel* ViewModelPtr = ViewModel.Get();
		OnHomeClicked = InArgs._OnHomeClicked;

		ExternalScrollbar = SNew(SScrollBar)
			.Thickness(FVector2D(4, 4))
			.Style(&FriendStyle.ScrollBarStyle)
			.AlwaysShowScrollbar(true);

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				[
					SNew(SButton)
					.Text(FText::FromString("Back"))
					.OnClicked(this, &SClanDetailsImpl::HandleHomeClicked)
				]
				+ SHorizontalBox::Slot()
				[
					SNew(STextBlock)
					.Text(ViewModel->GetClanTitle())
				]
				+ SHorizontalBox::Slot()
				.Padding(15, 0)
				.HAlign(HAlign_Right)
				[
					SNew(STextBlock)
					.Text(ViewModelPtr, &FClanInfoViewModel::GetListCountText)
				]
			]
		]);
	}

private:
	FReply HandleHomeClicked()
	{
		FReply Reply = FReply::Unhandled();
		Reply = OnHomeClicked.IsBound() ? OnHomeClicked.Execute() : FReply::Handled();
		return Reply;
	}

private:
	FSocialStyle FriendStyle;
	TSharedPtr<SScrollBar> ExternalScrollbar;
	TSharedPtr<FClanInfoViewModel> ViewModel;
	FOnClicked OnHomeClicked;
};

TSharedRef<SClanDetails> SClanDetails::New()
{
	return MakeShareable(new SClanDetailsImpl());
}

#undef LOCTEXT_NAMESPACE
