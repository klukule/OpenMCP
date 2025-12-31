// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendsListHeader.h"

#include "FriendListViewModel.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE ""

class SFriendsListHeaderImpl : public SFriendsListHeader
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedRef<FFriendListViewModel>& InViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		FontService = InFontService;
		FFriendListViewModel* ViewModelPtr = ViewModel.Get();

		bHighlighted = false;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SAssignNew(HeaderButton, SButton)
			.Visibility(ViewModelPtr, &FFriendListViewModel::GetListVisibility)
			.OnClicked(this, &SFriendsListHeaderImpl::HandleShowFriendsClicked)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ContentPadding(FMargin(0))
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Visibility(this, &SFriendsListHeaderImpl::GetHiglightVisibility)
					.Image(this, &SFriendsListHeaderImpl::GetButtonPressedColor)
				]
				+ SOverlay::Slot()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Center)
					.AutoWidth()
					.Padding(FriendStyle.SocialListStyle.FriendsListHeaderMargin)
					[
						SNew(STextBlock)
						.ColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsListHeaderImpl::GetButtonContentColor)))
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
						.Text(ViewModel->GetListName())
					]
					+ SHorizontalBox::Slot()
					.HAlign(HAlign_Left)
					.Padding(FriendStyle.SocialListStyle.FriendsListHeaderCountMargin)
					[
						SNew(STextBlock)
						.ColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsListHeaderImpl::GetButtonContentColor)))
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
						.Text(ViewModelPtr, &FFriendListViewModel::GetListCountText)
					]
				]
			]
		]);
	}

	DECLARE_DERIVED_EVENT(SFriendsListContainer, SFriendsListHeader::FOnFriendsListVisibilityChanged, FOnFriendsListVisibilityChanged)

	virtual FOnFriendsListVisibilityChanged& OnVisibilityChanged() override
	{
		return OnVisibilityChangedDelegate;
	}

	virtual void SetHighlighted(bool Highlighted) override
	{
		bHighlighted = Highlighted;
	}

private:
	FSlateColor GetButtonContentColor()
	{
		if (HeaderButton->IsHovered() || bHighlighted)
		{
			return FriendStyle.SocialListStyle.ButtonHoverContentColor;
		}
		return FriendStyle.SocialListStyle.ButtonContentColor;
	}

	const FSlateBrush* GetButtonPressedColor() const
	{
		if (HeaderButton->IsHovered())
		{
			return &FriendStyle.SocialListStyle.HeaderButtonStyle.Hovered;
		}
		return &FriendStyle.SocialListStyle.HeaderButtonStyle.Pressed;
	}

	EVisibility GetHiglightVisibility() const
	{
		return bHighlighted ? EVisibility::Visible : EVisibility::Hidden;
	}

	FReply HandleShowFriendsClicked()
	{
		OnVisibilityChanged().Broadcast(ViewModel->GetListType());
		return FReply::Handled();
	}

private:
	bool bHighlighted;

	TSharedPtr<FFriendsFontStyleService> FontService;
	FSocialStyle FriendStyle;
	TSharedPtr<FFriendListViewModel> ViewModel;
	FOnFriendsListVisibilityChanged OnVisibilityChangedDelegate;

	TSharedPtr<SButton> HeaderButton;
};

TSharedRef<SFriendsListHeader> SFriendsListHeader::New()
{
	return MakeShareable(new SFriendsListHeaderImpl());
}

#undef LOCTEXT_NAMESPACE
