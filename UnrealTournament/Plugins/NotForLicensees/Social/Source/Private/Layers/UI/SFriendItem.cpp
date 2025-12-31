// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendItem.h"
#include "FriendViewModel.h"
#include "SFriendsToolTip.h"
#include "SFriendsList.h"
#include "SAutoTextScroller.h"
#include "SActionMenu.h"
#include "SFriendItemToolTip.h"
#include "FriendContainerViewModel.h"

#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE "SFriendItem"

class SFriendItemImpl : public SFriendItem
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedRef<FFriendViewModel>& InViewModel, const TSharedRef<FFriendContainerViewModel>& InContainerViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		FontService = InFontService;
		FriendViewModel = InViewModel;
		FFriendViewModel* ViewModelPtr = FriendViewModel.Get();
		ContainerViewModel = InContainerViewModel;

		ContainerViewModel->OnCloseActionMenu().AddSP(this, &SFriendItemImpl::OnCloseActionMenu);

		SAssignNew(ActionMenu, SActionMenu, InFontService, ContainerViewModel).FriendStyle(&FriendStyle);
		ActionMenu->SetFriendViewModel(FriendViewModel.ToSharedRef());

		SAssignNew(PresenceAutoScroller, SAutoTextScroller, FontService.ToSharedRef())
		.Style(&FriendStyle)
		.Text(ViewModelPtr, &FFriendViewModel::GetFriendLocation);

		TAttribute<FMargin> IconMargin = TAttribute<FMargin>::Create(TAttribute<FMargin>::FGetter::CreateSP(this, &SFriendItemImpl::PlatformIconMargin));

		SAssignNew(PlatformIdentifierBox, SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.Padding(FriendStyle.SocialListStyle.FriendItemPlatformMargin)
			.Visibility(this, &SFriendItemImpl::PlatformIconVisibility)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Visibility(this, &SFriendItemImpl::PCIconVisibility)
					.Image(&FriendStyle.SocialListStyle.PCIconBrush)
				]
				+ SOverlay::Slot()
				[
					SNew(SImage)
					.Visibility(this, &SFriendItemImpl::ConsoleIconVisibility)
					.Image(&FriendStyle.SocialListStyle.ConsoleIconBrush)
				]
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.Visibility(this, &SFriendItemImpl::PlatformIconVisibility)
			.HeightOverride(FriendStyle.SocialListStyle.PCIconBrush.ImageSize.Y)
			[
				SNew(SSeparator)
				.Orientation(Orient_Vertical)
				.SeparatorImage(&FriendStyle.SocialListStyle.PresenceSeperatorBrush)
				.Thickness(FriendStyle.SocialListStyle.PresenceSeperatorThickness)
				.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultDullFontColor)
			]
		]
		+ SHorizontalBox::Slot()
		.Padding(IconMargin)
		.VAlign(VAlign_Center)
		[
			PresenceAutoScroller.ToSharedRef()
		];

		SAssignNew(ToolTip, SFriendItemToolTip, FontService.ToSharedRef(), FriendViewModel.ToSharedRef())
		.FriendStyle(&FriendStyle);

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SAssignNew(MenuAnchor, SMenuAnchor)
				.Placement(ContainerViewModel->GetIsWindowed() ? MenuPlacement_MenuRight : MenuPlacement_MenuLeft)
				.OnMenuOpenChanged(this, &SFriendItemImpl::OnMenuOpenChanged)
			]
			+ SOverlay::Slot()
			[
				SAssignNew(ToolTipAnchor, SMenuAnchor)
				.Placement(ContainerViewModel->GetIsWindowed() ? MenuPlacement_MenuRight : MenuPlacement_MenuLeft)
				.UseApplicationMenuStack(false)
			]
			+ SOverlay::Slot()
			[
				SAssignNew(FriendButton, SButton)
				.OnHovered(FSimpleDelegate::CreateSP(this, &SFriendItemImpl::OnHovor))
				.OnUnhovered(FSimpleDelegate::CreateSP(this, &SFriendItemImpl::OnUnhover))
				.ButtonStyle(&FriendStyle.SocialListStyle.FriendItemButtonStyle)
				.ContentPadding(0)
				[
					SNew(SBorder)
					.OnMouseDoubleClick(this, &SFriendItemImpl::OnDoubleClick)
					.OnMouseButtonDown(this, &SFriendItemImpl::OnMouseDown)
					.Padding(FMargin(0))
					.BorderBackgroundColor(FLinearColor::Transparent)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()
						[
							SNew(SImage)
							.Visibility(this, &SFriendItemImpl::ActionVisibility)
							.Image(this, &SFriendItemImpl::GetButtonPressedColor)
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						[
							SNew(SImage)
							.Visibility(this, &SFriendItemImpl::GetArrowVisibility, false)
							.Image(&FriendStyle.SocialListStyle.ActionMenuArrowBrush)
						]
						+ SOverlay::Slot()
						.HAlign(HAlign_Right)
						.VAlign(VAlign_Center)
						[
							SNew(SImage)
							.Visibility(this, &SFriendItemImpl::GetArrowVisibility, true)
							.Image(&FriendStyle.SocialListStyle.ActionMenuArrowRightBrush)
							.ColorAndOpacity(ToolTip.ToSharedRef(), &SFriendItemToolTip::GetContentColor)
						]
						+ SOverlay::Slot()
						.Padding(FriendStyle.SocialListStyle.FriendItemMargin)
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot()
							.Padding(FriendStyle.SocialListStyle.FriendItemStatusMargin)
							.AutoWidth()
							.VAlign(VAlign_Center)
							.HAlign(HAlign_Left)
							[
								SNew(SImage)
								.Image(this, &SFriendItemImpl::GetStatusBrush)
							]
							+ SHorizontalBox::Slot()
							.Padding(FriendStyle.SocialListStyle.FriendItemStatusMargin)
							.VAlign(VAlign_Center)
							.FillWidth(1)
							[
								SNew(SVerticalBox)
								+ SVerticalBox::Slot()
								.AutoHeight()
								[
									SNew(STextBlock)
									.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
									.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
									.Text(this, &SFriendItemImpl::GetFriendName)
								]
								+ SVerticalBox::Slot()
								.Expose(AutoScrollerSlot)
								.AutoHeight()
								.VAlign(VAlign_Center)
								.HAlign(HAlign_Left)
							]
							+ SHorizontalBox::Slot()
							.AutoWidth()
							.Padding(FriendStyle.SocialListStyle.FriendItemPresenceMargin)
							.VAlign(VAlign_Center)
							.HAlign(HAlign_Center)
							[
								SNew(SBox)
								.WidthOverride(FriendStyle.SocialListStyle.FriendImageBrush.ImageSize.X)
								.HeightOverride(FriendStyle.SocialListStyle.FriendImageBrush.ImageSize.Y)
								[
									SNew(SImage)
									.Visibility(this, &SFriendItemImpl::GetPresenceVisibility)
									.Image(this, &SFriendItemImpl::GetPresenceBrush)
								]
							]
						]
					]
				]
			]
		]);

		if (FriendViewModel->DisplayPresenceScroller())
		{
			AutoScrollerSlot->AttachWidget(PlatformIdentifierBox.ToSharedRef());
		}
	}

private:
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		FSlateRenderTransform Test = AllottedGeometry.GetAccumulatedRenderTransform();
		RenderTranslation = Test.GetTranslation();
	}

	void OnHovor()
	{
		PresenceAutoScroller->Start();
		if (ToolTip->HasTip() && !ContainerViewModel->IsActionMenuOpen())
		{
			ToolTipAnchor->SetMenuContent(ToolTip.ToSharedRef());
			ToolTip->PlayIntroAnim();
			ToolTipAnchor->SetIsOpen(true);
		}
	}

	void OnUnhover()
	{
		PresenceAutoScroller->Stop();
		if (ToolTipAnchor->IsOpen())
		{
			ToolTipAnchor->SetIsOpen(false);
		}
	}

	EVisibility GetArrowVisibility(bool bRightArrow) const
	{
		if (ToolTipAnchor.IsValid() && ToolTipAnchor->IsOpen())
		{
			if ((bRightArrow && ToolTipAnchor->GetMenuPosition().X > RenderTranslation.X) ||
				(!bRightArrow && ToolTipAnchor->GetMenuPosition().X < RenderTranslation.X))
			{
				return EVisibility::Visible;
			}
		}
		if (MenuAnchor.IsValid() && MenuAnchor->IsOpen())
		{
			if ((bRightArrow && MenuAnchor->GetMenuPosition().X > RenderTranslation.X) ||
				(!bRightArrow && MenuAnchor->GetMenuPosition().X < RenderTranslation.X))
			{
				return EVisibility::Visible;
			}
		}
		return EVisibility::Collapsed;
	}

	EVisibility PCIconVisibility() const
	{
		return FriendViewModel->DisplayPCIcon() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility ConsoleIconVisibility() const
	{
		return FriendViewModel->DisplayConsoleIcon() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility PlatformIconVisibility() const
	{
		return FriendViewModel->DisplayConsoleIcon() || FriendViewModel->DisplayPCIcon() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	FMargin PlatformIconMargin() const
	{
		return FriendViewModel->DisplayPCIcon() || FriendViewModel->DisplayConsoleIcon() ? FriendStyle.SocialListStyle.FriendItemTextScrollerMargin : FMargin(0, 0, 0, 0);
	}

	EVisibility ActionVisibility() const
	{
		return MenuAnchor->IsOpen() ? EVisibility::Visible : EVisibility::Hidden;
	}

	FReply OnDoubleClick(const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent)
	{
		FriendViewModel->PerformAction(EFriendActionType::Chat);
		return FReply::Handled();
	}

	FReply OnMouseDown(const FGeometry& InMyGeometry, const FPointerEvent& InMouseEvent)
	{
		OnUnhover();
		ContainerViewModel->SetActionMenuOpen(true);
		MenuAnchor->SetIsOpen(false);
		MenuAnchor->SetMenuContent(ActionMenu.ToSharedRef());
		MenuAnchor->SetIsOpen(true);

		ActionMenu->SetFriendViewModel(FriendViewModel.ToSharedRef());
		ActionMenu->PlayIntroAnim();
		return FReply::Handled();
	}

	void OnMenuOpenChanged(bool bIsOpen)
	{
		if (!bIsOpen)
		{
			ContainerViewModel->SetActionMenuOpen(false);
		}
	}

	void OnCloseActionMenu()
	{
		MenuAnchor->SetIsOpen(false);
	}

	EVisibility GetPresenceVisibility() const
	{
		if (FriendViewModel.IsValid() && FriendViewModel->IsOnline())
		{
			return EVisibility::Visible;
		}
		return EVisibility::Hidden;
	}

	const FSlateBrush* GetPresenceBrush() const
	{
		return FriendViewModel->GetPresenceBrush();
	}

	const FSlateBrush* GetStatusBrush() const
	{
		switch (FriendViewModel->GetOnlineStatus())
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
	TSharedPtr<SMenuAnchor> ToolTipAnchor;

	TSharedPtr<SFriendItemToolTip> ToolTip;

	TSharedPtr<SAutoTextScroller> PresenceAutoScroller;

	TSharedPtr<SHorizontalBox> PlatformIdentifierBox;

	SVerticalBox::FSlot* AutoScrollerSlot;

	TSharedPtr<FFriendsFontStyleService> FontService;

	TSharedPtr<FFriendViewModel> FriendViewModel;
	TSharedPtr<FFriendContainerViewModel> ContainerViewModel;

	FSocialStyle FriendStyle;

	TSharedPtr<SActionMenu> ActionMenu;
	TSharedPtr<SButton> FriendButton;
	FVector2D RenderTranslation;
};

TSharedRef<SFriendItem> SFriendItem::New()
{
	return MakeShareable(new SFriendItemImpl());
}

#undef LOCTEXT_NAMESPACE
