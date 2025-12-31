// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendsListSettingsMenu.h"
#include "SChatChromeSettings.h"

#include "ChatSettingsViewModel.h"
#include "ChatSettingsService.h"

#include "FriendsFontStyleService.h"
#include "ChatSettingsService.h"

#define LOCTEXT_NAMESPACE ""

class SFriendsListSettingsMenuImpl : public SFriendsListSettingsMenu
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FChatSettingsService>& InSettingsService, const TSharedRef<FFriendsFontStyleService> InFontService)
	{
		FontService = InFontService;
		SettingsService = InSettingsService;
		FriendStyle = *InArgs._FriendStyle;
		Opacity = InArgs._Opacity;

		TArray<EChatSettingsType::Type> FriendsListSettings;
		FriendsListSettings.Add(EChatSettingsType::HideOffline);
		FriendsListSettings.Add(EChatSettingsType::HideOutgoing);
		FriendsListSettings.Add(EChatSettingsType::HideSuggestions);
		FriendsListSettings.Add(EChatSettingsType::HideRecent);
		FriendsListSettings.Add(EChatSettingsType::HideBlocked);
		FriendsListSettings.Add(EChatSettingsType::ShowNotifications);
		FriendsListSettings.Add(EChatSettingsType::ShowTimeStamps);
		FriendsListSettings.Add(EChatSettingsType::FilterMatureLanguage);
		FriendsListSettings.Add(EChatSettingsType::DisplayCharacterNames);
		FriendsListSettings.Add(EChatSettingsType::FontSize);

		TSharedPtr<FChatSettingsViewModel> ChatSettingsViewModel = FChatSettingsViewModelFactory::Create(SettingsService.ToSharedRef());

		TSharedPtr<SScrollBar> ExternalScrollbar = SNew(SScrollBar)
			.Thickness(FVector2D(4, 4))
			.Style(&FriendStyle.ScrollBarStyle);

		TSharedPtr<SScrollBox> ScrollList;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SBorder)
			.BorderImage(&FriendStyle.SocialListStyle.FriendsListBackground)
			.BorderBackgroundColor(this, &SFriendsListSettingsMenuImpl::GetBackgroundOpacityFadeColor)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SAssignNew(BackButton, SButton)
					.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
					.ButtonColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetOpacityFadeColor)
					.ContentPadding(FriendStyle.SocialListStyle.SubMenuBackButtonMargin)
					.OnClicked(this, &SFriendsListSettingsMenuImpl::HandleBackButtonClicked)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.HAlign(HAlign_Left)
						.VAlign(VAlign_Center)
						.AutoWidth()
						.Padding(FriendStyle.SocialListStyle.SubMenuBackIconMargin)
						[
							SNew(SImage)
							.ColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetBackButtonContentColor)
							.Image(&FriendStyle.SocialListStyle.BackBrush)
						]
						+ SHorizontalBox::Slot()
						.HAlign(HAlign_Center)
						.AutoWidth()
						[
							SNew(SSeparator)
							.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
							.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
							.Orientation(EOrientation::Orient_Vertical)
							.ColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetOpacityFadeColor)
						]
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.SocialListStyle.SubMenuPageIconMargin)
						.HAlign(HAlign_Center)
						.VAlign(VAlign_Center)
						.AutoWidth()
						[
							SNew(SImage)
							.Image(&FriendStyle.SocialListStyle.SettingsBrush)
							.ColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetBackButtonContentColor)
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("Settings", "SETTINGS"))
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
							.ColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetBackButtonContentColor)
						]
					]
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SSeparator)
					.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
					.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
					.ColorAndOpacity(this, &SFriendsListSettingsMenuImpl::GetOpacityFadeColor)
				]
				+ SVerticalBox::Slot()
				.Padding(FriendStyle.SocialListStyle.SubMenuListMargin)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SAssignNew(ScrollList, SScrollBox)
						.ExternalScrollbar(ExternalScrollbar.ToSharedRef())
					]
					+ SOverlay::Slot()
					.HAlign(HAlign_Right)
					.Padding(FMargin(10, 20, 10, 20))
					[
						ExternalScrollbar.ToSharedRef()
					]
				]
			]
		]);

		ScrollList->AddSlot()
		[
			SNew(SChatChromeSettings, ChatSettingsViewModel, FontService.ToSharedRef())
			.FriendStyle(&FriendStyle)
			.Settings(FriendsListSettings)
			.Opacity(Opacity)
		];
	}

	virtual void Initialize() override
	{
		FSlateApplication::Get().SetKeyboardFocus(BackButton, EFocusCause::SetDirectly);
	}

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
	{
		FKey KeyPressed = InKeyEvent.GetKey();
		if (SettingsService->IsBackKey(KeyPressed))
		{
			HandleBackButtonClicked();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

private:
	DECLARE_DERIVED_EVENT(SFriendsListSettingsMenu, SFriendsListSettingsMenu::FOnCloseEvent, FOnCloseEvent);

	virtual FOnCloseEvent& OnCloseEvent() override
	{
		return OnCloseDelegate;
	}

	FSlateColor GetOpacityFadeColor() const
	{
		return FLinearColor(1, 1, 1, Opacity.Get());
	}

	FSlateColor GetBackgroundOpacityFadeColor() const
	{
		return FLinearColor(1, 1, 1, Opacity.Get() * 0.9f);
	}

	FSlateColor GetButtonContentColor(TSharedPtr<SButton> Button) const
	{
		FLinearColor ButtonColor = FriendStyle.SocialListStyle.ButtonContentColor.GetSpecifiedColor();
		if (Button.IsValid() && Button->IsHovered())
		{
			ButtonColor = FriendStyle.SocialListStyle.ButtonHoverContentColor.GetSpecifiedColor();
		}
		ButtonColor.A = Opacity.Get();
		return ButtonColor;
	}

	FSlateColor GetBackButtonContentColor() const
	{
		return GetButtonContentColor(BackButton);
	}

	FReply HandleBackButtonClicked()
	{
		OnCloseDelegate.Broadcast();
		return FReply::Handled();
	}

	TSharedPtr<FFriendsFontStyleService> FontService;

	FOnCloseEvent OnCloseDelegate;
	TSharedPtr<FChatSettingsService> SettingsService;
	FSocialStyle FriendStyle;
	TSharedPtr<SButton> BackButton;
	TAttribute<float> Opacity;
};

TSharedRef<SFriendsListSettingsMenu> SFriendsListSettingsMenu::New()
{
	return MakeShareable(new SFriendsListSettingsMenuImpl());
}

#undef LOCTEXT_NAMESPACE
