// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SNoneFriendItem.h"
#include "FriendViewModel.h"
#include "SActionMenu.h"
#include "FriendContainerViewModel.h"

#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE ""

class SNoneFriendItemImpl : public SNoneFriendItem
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedRef<FFriendViewModel>& InViewModel, const TSharedRef<FFriendContainerViewModel>& InContainerViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		FontService = InFontService;
		FriendViewModel = InViewModel;
		FFriendViewModel* ViewModelPtr = FriendViewModel.Get();
		ContainerViewModel = InContainerViewModel;

		ContainerViewModel->OnCloseActionMenu().AddSP(this, &SNoneFriendItemImpl::OnCloseActionMenu);

		SAssignNew(ActionMenu, SActionMenu, InFontService, ContainerViewModel).FriendStyle(&FriendStyle);
		ActionMenu->SetFriendViewModel(FriendViewModel.ToSharedRef());

		SVerticalBox::FSlot* AlternateNameSlot;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SAssignNew(MenuAnchor, SMenuAnchor)
				.Placement(ContainerViewModel->GetIsWindowed() ? MenuPlacement_MenuRight : MenuPlacement_MenuLeft)
				.MenuContent(ActionMenu.ToSharedRef())
			]
			+ SOverlay::Slot()
			.VAlign(VAlign_Fill)
			[
				SAssignNew(FriendButton, SButton)
				.ButtonStyle(&FriendStyle.SocialListStyle.FriendItemButtonStyle)
				.OnClicked(this, &SNoneFriendItemImpl::OnActionButtonClicked)
				.ContentPadding(0)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SImage)
						.Visibility(this, &SNoneFriendItemImpl::ActionVisibility)
						.Image(this, &SNoneFriendItemImpl::GetButtonPressedColor)
					]
					+ SOverlay::Slot()
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Center)
					[
						SNew(SImage)
						.Visibility(this, &SNoneFriendItemImpl::ActionVisibility)
						.Image(&FriendStyle.SocialListStyle.ActionMenuArrowBrush)
					]
					+ SOverlay::Slot()
					[
						SNew(SBox)
						.VAlign(VAlign_Center)
						.HeightOverride(FriendStyle.SocialListStyle.NoneFriendContentHeight)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.Padding(FriendStyle.SocialListStyle.NoneFriendContentMargin)
							.VAlign(VAlign_Center)
							.AutoHeight()
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot()
								.VAlign(VAlign_Center)
								.AutoWidth()
								[
									SNew(SBox)
									.WidthOverride(FriendStyle.SocialListStyle.NoneFriendIconWidth)
									.HAlign(HAlign_Center)
									.VAlign(VAlign_Center)
									[
										SNew(SImage)
										.Image(&FriendStyle.SocialListStyle.EpicIconBrush)
									]
								]
								+ SHorizontalBox::Slot()
								.VAlign(VAlign_Center)
								[
									SNew(STextBlock)
									.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
									.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
									.Text(FText::FromString(ViewModelPtr->GetName()))
								]
							]
							+ SVerticalBox::Slot()
							.Padding(FriendStyle.SocialListStyle.NoneFriendContentMargin)
							.VAlign(VAlign_Center)
							.AutoHeight()
							.Expose(AlternateNameSlot)
						]
					]
				]
			]
		]);

		FString AlternateName = ViewModelPtr->GetAlternateName();
		if (!AlternateName.IsEmpty())
		{
			AlternateNameSlot->AttachWidget(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.AutoWidth()
				[
					SNew(SBox)
					.WidthOverride(FriendStyle.SocialListStyle.NoneFriendIconWidth)
					.HAlign(HAlign_Center)
					.VAlign(VAlign_Center)
					[
						SNew(SImage)
						.Image(&FriendStyle.SocialListStyle.ConsoleIconBrush)
					]
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(FText::FromString(AlternateName))
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
					.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
				]);
		}
	}

private:
	void OnCloseActionMenu()
	{
		MenuAnchor->SetIsOpen(false);
	}

	EVisibility ActionVisibility() const
	{
		return MenuAnchor->IsOpen() ? EVisibility::Visible : EVisibility::Hidden;
	}

	FReply OnActionButtonClicked()
	{
		MenuAnchor->SetIsOpen(true);
		ActionMenu->SetFriendViewModel(FriendViewModel.ToSharedRef());
		ActionMenu->PlayIntroAnim();
		return FReply::Handled();
	}

	const FSlateBrush* GetButtonPressedColor() const
	{
		if (FriendButton->IsHovered())
		{
			return &FriendStyle.SocialListStyle.HeaderButtonStyle.Hovered;
		}
		return &FriendStyle.SocialListStyle.HeaderButtonStyle.Pressed;
	}

	FText GetFriendName() const
	{
		return FText::FromString(FriendViewModel->GetName());
	}

	virtual bool SupportsKeyboardFocus() const override
	{
		return true;
	}

private:
	TSharedPtr<SMenuAnchor> MenuAnchor;

	TSharedPtr<FFriendsFontStyleService> FontService;

	TSharedPtr<FFriendViewModel> FriendViewModel;
	TSharedPtr<FFriendContainerViewModel> ContainerViewModel;

	FSocialStyle FriendStyle;

	TSharedPtr<SActionMenu> ActionMenu;

	TSharedPtr<SButton> FriendButton;
};

TSharedRef<SNoneFriendItem> SNoneFriendItem::New()
{
	return MakeShareable(new SNoneFriendItemImpl());
}

#undef LOCTEXT_NAMESPACE
