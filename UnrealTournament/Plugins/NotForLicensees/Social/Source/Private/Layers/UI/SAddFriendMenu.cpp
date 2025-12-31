// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SAddFriendMenu.h"
#include "FriendContainerViewModel.h"
#include "FriendsFontStyleService.h"
#include "ChatSettingsService.h"

#define LOCTEXT_NAMESPACE ""

class SAddFriendMenuImpl : public SAddFriendMenu
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendContainerViewModel>& InFriendsViewModel, const TSharedRef<FFriendsFontStyleService> InFontService)
	{
		FontService = InFontService;
		FriendStyle = *InArgs._FriendStyle;
		FriendsViewModel = InFriendsViewModel;
		Opacity = InArgs._Opacity;

		FontService->OnUserFontChanged().AddSP(this, &SAddFriendMenuImpl::CreateEditable);

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SBorder)
			.BorderImage(&FriendStyle.SocialListStyle.FriendsListBackground)
			.BorderBackgroundColor(this, &SAddFriendMenuImpl::GetBackgroundOpacityFadeColor)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					GetBackButton(InArgs)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SSeparator)
					.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
					.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
					.ColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.HAlign(HAlign_Center)
					.AutoWidth()
					.Padding(FriendStyle.SocialListStyle.SubMenuSearchIconMargin)
					[
						SNew(SImage)
						.Image(&FriendStyle.SocialListStyle.SearchBrush)
						.ColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
					]
					+ SHorizontalBox::Slot()
					.VAlign(VAlign_Center)
					.Padding(FriendStyle.SocialListStyle.SubMenuSearchTextMargin)
					.Expose(EditbaleTextSlot)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SSeparator)
					.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
					.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
					.ColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SSpacer)
					.Size(FriendStyle.SocialListStyle.AddButtonSpacing)
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					GetAddButton(InArgs)
				]
			]
		]);

		CreateEditable();
	}

	virtual void CreateEditable()
	{
		EditbaleTextSlot->DetachWidget();

		SAssignNew(FriendNameTextBox, SMultiLineEditableTextBox)
		.BackgroundColor(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
		.ForegroundColor(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
		.Style(&FriendStyle.SocialListStyle.AddFriendEditableTextStyle)
		.ClearKeyboardFocusOnCommit(false)
		.OnTextCommitted(this, &SAddFriendMenuImpl::HandleFriendEntered)
		.HintText(LOCTEXT("AddFriendHint", "Lookup by Epic Display Name or Email Address"))
		.OnTextChanged(this, &SAddFriendMenuImpl::HandleTextChanged)
		.ModiferKeyForNewLine(EModifierKey::Shift)
		.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
		.AutoWrapText(true);

		EditbaleTextSlot->AttachWidget(FriendNameTextBox->AsShared());
	}

	virtual void Initialize() override
	{
		FriendNameTextBox->SetText(FText::GetEmpty());
		FSlateApplication::Get().SetKeyboardFocus(FriendNameTextBox, EFocusCause::SetDirectly);
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		return FReply::Handled();
	}

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
	{
		FKey KeyPressed = InKeyEvent.GetKey();
		if (FriendsViewModel->GetChatSettingsService()->IsBackKey(KeyPressed))
		{
			HandleBackButtonClicked();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}

private:
	DECLARE_DERIVED_EVENT(SAddFriendMenu, SAddFriendMenu::FOnCloseEvent, FOnCloseEvent);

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

	TSharedRef<SWidget> GetAddButton(const FArguments& InArgs)
	{
		TSharedPtr<STextBlock> AddFriendButtonText = SNew(STextBlock)
			.Text(LOCTEXT("Add", "ADD"))
			.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont);

		TSharedPtr<SButton> Button = SNew(SButton)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ButtonColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
			.ContentPadding(FriendStyle.SocialListStyle.AddButtonMargin)
			.OnClicked(this, &SAddFriendMenuImpl::HandleAddButtonClicked)
			.HAlign(HAlign_Center)
			[
				AddFriendButtonText.ToSharedRef()
			];

		AddFriendButtonText->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SAddFriendMenuImpl::GetButtonContentColor, Button)));

		return
				SNew(SBorder)
				.Padding(FMargin(FriendStyle.SocialListStyle.SubMenuSeperatorThickness))
				[
					Button.ToSharedRef()
				];
	}

	TSharedRef<SWidget> GetBackButton(const FArguments& InArgs)
	{
		TSharedPtr<SImage> BackButtonImage = SNew(SImage)
			.Image(&FriendStyle.SocialListStyle.BackBrush);

		TSharedPtr<SImage> MenuIcon = SNew(SImage)
			.Image(&FriendStyle.SocialListStyle.AddFriendButtonContentBrush);

		TSharedPtr<STextBlock> BackButtonText = SNew(STextBlock)
			.Text(LOCTEXT("AddFriend", "ADD A FRIEND"))
			.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont);

		TSharedPtr<SButton> Button = SNew(SButton)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ButtonColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
			.ContentPadding(FriendStyle.SocialListStyle.SubMenuBackButtonMargin)
			.OnClicked(this, &SAddFriendMenuImpl::HandleBackButtonClicked)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Center)
				.AutoWidth()
				.Padding(FriendStyle.SocialListStyle.SubMenuBackIconMargin)
				[
					BackButtonImage.ToSharedRef()
				]
				+ SHorizontalBox::Slot()
				.HAlign(HAlign_Center)
				.AutoWidth()
				[
					SNew(SSeparator)
					.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
					.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
					.Orientation(EOrientation::Orient_Vertical)
					.ColorAndOpacity(this, &SAddFriendMenuImpl::GetOpacityFadeColor)
				]
				+ SHorizontalBox::Slot()
				.Padding(FriendStyle.SocialListStyle.SubMenuPageIconMargin)
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Center)
				.AutoWidth()
				[
					MenuIcon.ToSharedRef()
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					BackButtonText.ToSharedRef()
				]
			];

		BackButtonImage->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SAddFriendMenuImpl::GetButtonContentColor, Button)));
		MenuIcon->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SAddFriendMenuImpl::GetButtonContentColor, Button)));
		BackButtonText->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SAddFriendMenuImpl::GetButtonContentColor, Button)));

		return Button.ToSharedRef();
	}

	FSlateColor GetButtonContentColor(TSharedPtr<SButton> Button)
	{
		FLinearColor ButtonColor = FriendStyle.SocialListStyle.ButtonContentColor.GetSpecifiedColor();
		if (Button.IsValid() && Button->IsHovered())
		{
			ButtonColor = FriendStyle.SocialListStyle.ButtonHoverContentColor.GetSpecifiedColor();
		}
		ButtonColor.A = Opacity.Get();
		return ButtonColor;
	}

	void HandleFriendEntered(const FText& CommentText, ETextCommit::Type CommitInfo)
	{
		if (CommitInfo == ETextCommit::OnEnter)
		{
			FriendsViewModel->RequestFriend(CommentText);
			HandleBackButtonClicked();
		}
	}

	void HandleTextChanged(const FText& CurrentText)
	{
		FString CurrentTextString = CurrentText.ToString();
		if (CurrentTextString.Len() > 254)
		{
			FriendNameTextBox->SetText(FText::FromString(CurrentTextString.Left(254)));
		}
	}

	FReply HandleBackButtonClicked()
	{
		OnCloseDelegate.Broadcast();
		return FReply::Handled();
	}

	FReply HandleAddButtonClicked()
	{
		FText NameEntered = FriendNameTextBox->GetText();
		if (!NameEntered.IsEmpty())
		{
			HandleFriendEntered(NameEntered, ETextCommit::OnEnter);
		}
		return FReply::Handled();
	}

	TSharedPtr<FFriendsFontStyleService> FontService;

	FSocialStyle FriendStyle;
	TSharedPtr<FFriendContainerViewModel> FriendsViewModel;
	FOnCloseEvent OnCloseDelegate;

	TSharedPtr<SMultiLineEditableTextBox> FriendNameTextBox;

	TAttribute<float> Opacity;

	SHorizontalBox::FSlot* EditbaleTextSlot;
};

TSharedRef<SAddFriendMenu> SAddFriendMenu::New()
{
	return MakeShareable(new SAddFriendMenuImpl());
}

#undef LOCTEXT_NAMESPACE
