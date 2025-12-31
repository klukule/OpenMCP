// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SConfirmation.h"
#include "FriendContainerViewModel.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE ""

class SConfirmationImpl : public SConfirmation
{
public:
	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendContainerViewModel>& InContainerViewModel, const TSharedRef<FFriendsFontStyleService>& InFontService)
	{
		FontService = InFontService;
		FriendStyle = *InArgs._FriendStyle;
		ContainerViewModel = InContainerViewModel;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SBorder)
			.BorderImage(&FriendStyle.SocialListStyle.FriendsContainerBackground)
			.BorderBackgroundColor(FLinearColor(0, 0, 0, 0.8f))
			.Padding(FriendStyle.SocialListStyle.ConfirmationBorderMargin)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.VAlign(VAlign_Bottom)
				[
					SNew(STextBlock)
					.Justification(ETextJustify::Center)
					.AutoWrapText(true)
					.Text(this, &SConfirmationImpl::GetDescription)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
					.ColorAndOpacity(FLinearColor::White)
				]
				+ SVerticalBox::Slot()
				.Padding(0, 60)
				.VAlign(VAlign_Top)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.Padding(FriendStyle.SocialListStyle.ConfirmationButtonMargin)
					[
						SNew(SButton)
						.ButtonStyle(&FriendStyle.SocialListStyle.ConfirmButtonStyle)
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						.OnClicked(this, &SConfirmationImpl::HandleConfirmButtonClicked)
						.ContentPadding(FriendStyle.SocialListStyle.ConfirmationButtonContentMargin)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("Yes", "Yes"))
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
							.ColorAndOpacity(FLinearColor::White)
						]
					]
					+ SHorizontalBox::Slot()
					.Padding(FriendStyle.SocialListStyle.ConfirmationButtonMargin)
					[
						SNew(SButton)
						.ButtonStyle(&FriendStyle.SocialListStyle.CancelButtonStyle)
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						.OnClicked(this, &SConfirmationImpl::HandleCancelButtonClicked)
						.ContentPadding(FriendStyle.SocialListStyle.ConfirmationButtonContentMargin)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("Cancel", "Cancel"))
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
							.ColorAndOpacity(FLinearColor::White)
						]
					]
				]
			]
		]);
	}

private:
	FText GetDescription() const
	{
		return ContainerViewModel->GetConfirmDescription();
	}

	FReply HandleCancelButtonClicked()
	{
		ContainerViewModel->OnCancel();
		return FReply::Handled();
	}

	FReply HandleConfirmButtonClicked()
	{
		ContainerViewModel->OnConfirm();
		return FReply::Handled();
	}

	TSharedPtr<FFriendsFontStyleService> FontService;
	FSocialStyle FriendStyle;
	TSharedPtr<FFriendContainerViewModel> ContainerViewModel;
};

TSharedRef<SConfirmation> SConfirmation::New()
{
	return MakeShareable(new SConfirmationImpl());
}

#undef LOCTEXT_NAMESPACE
