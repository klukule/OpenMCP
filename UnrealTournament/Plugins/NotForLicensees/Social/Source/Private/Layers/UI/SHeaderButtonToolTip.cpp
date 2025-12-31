// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SHeaderButtonToolTip.h"

#include "FriendsFontStyleService.h"
#include "FriendContainerViewModel.h"
#include "FriendsUserViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SHeaderButtonToolTipImpl : public SHeaderButtonToolTip
{
public:
	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService> InFontService, const TSharedRef<class FFriendContainerViewModel>& InViewModel)
	{
		FontService = InFontService;
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		bUseEffects = false;

		const float AnimTimePerItem = 0.3f;
		const float AnimStartDelay = 0.25f;

		if (bUseEffects)
		{
			CurveHandle = CurveSequence.AddCurve(AnimStartDelay, AnimTimePerItem);
		}


		TSharedPtr<SVerticalBox> VerticalBox = SNew(SVerticalBox);

		if (InArgs._ShowStatus)
		{
			VerticalBox->AddSlot()
			           .AutoHeight()
			           .Padding(FMargin(FriendStyle.SocialListStyle.ToolTipMargin))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.Padding(FriendStyle.SocialListStyle.TipStatusMargin)
				.AutoWidth()
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Left)
				[
					SNew(SImage)
					.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetContentColor)
					.Image(this, &SHeaderButtonToolTipImpl::GetStatusBrush)
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Left)
				.AutoWidth()
				[
					SNew(STextBlock)
					.Visibility(InArgs._ShowStatus ? EVisibility::Visible : EVisibility::Collapsed)
					.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetContentColor)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
					.Text(FText::FromString(ViewModel->GetUserViewModel()->GetName()))
				]
				+ SHorizontalBox::Slot()
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Left)
				.AutoWidth()
				[
					SNew(STextBlock)
					.Visibility(InArgs._ShowStatus ? EVisibility::Visible : EVisibility::Collapsed)
					.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetDullContentColor)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetSmallFont)
					.Text(this, &SHeaderButtonToolTipImpl::GetOnlineStatusText)
				]
			];

			VerticalBox->AddSlot()
			           .AutoHeight()
			[
				SNew(SSeparator)
				.Visibility(InArgs._ShowStatus ? EVisibility::Visible : EVisibility::Collapsed)
				.SeparatorImage(&FriendStyle.SocialListStyle.SeperatorBrush)
				.Thickness(FriendStyle.SocialListStyle.SubMenuSeperatorThickness)
				.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetContentColor)
			];
		}


		VerticalBox->AddSlot()
		           .AutoHeight()
		           .HAlign(HAlign_Left)
		           .VAlign(VAlign_Center)
		           .Padding(FMargin(FriendStyle.SocialListStyle.ToolTipMargin))
		[
			SNew(STextBlock)
			.Text(InArgs._Tip)
			.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
			.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetContentColor)
		];

		SVerticalBox::FSlot* TipSlot;
		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.HAlign(HAlign_Center)
			.Expose(TipSlot)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBorder)
				.Padding(FMargin(FriendStyle.SocialListStyle.SubMenuSeperatorThickness))
				.BorderImage(&FriendStyle.SocialListStyle.FriendsContainerBackground)
				.BorderBackgroundColor(this, &SHeaderButtonToolTipImpl::GetContentColor)
				[
					SNew(SBorder)
					.HAlign(HAlign_Left)
					.VAlign(VAlign_Center)
					.BorderImage(&FriendStyle.SocialListStyle.FriendsListBackground)
					.BorderBackgroundColor(this, &SHeaderButtonToolTipImpl::GetContentColor)
					.Padding(0)
					[
						VerticalBox.ToSharedRef()
					]
				]
			]
		]);

		if (bUseEffects)
		{
			TipSlot->AttachWidget(
				SNew(SImage)
				.Image(&FriendStyle.SocialListStyle.ToolTipArrowBrush)
				.ColorAndOpacity(this, &SHeaderButtonToolTipImpl::GetContentColor));
		}
	}

	virtual void PlayIntroAnim() override
	{
		if (bUseEffects)
		{
			CurveSequence.Play(AsShared());
		}
	}

private:
	const FSlateBrush* GetStatusBrush() const
	{
		EOnlinePresenceState::Type PresenceType = ViewModel->GetUserViewModel()->GetOnlineStatus();

		switch (PresenceType)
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

	FText GetOnlineStatusText() const
	{
		return FText::Format(LOCTEXT("StatusStringFormat", " - {0}"), EOnlinePresenceState::ToLocText(ViewModel->GetUserViewModel()->GetOnlineStatus()));
	}

	FSlateColor GetContentColor() const
	{
		FLinearColor BorderColor = FLinearColor::White;
		if (bUseEffects)
		{
			float Lerp = CurveHandle.GetLerp();
			if (Lerp < 1.0f)
			{
				BorderColor.A = 1.0f * Lerp;
			}
		}
		return BorderColor;
	}

	FSlateColor GetDullContentColor() const
	{
		FLinearColor BorderColor = FLinearColor::Gray;
		if (bUseEffects)
		{
			float Lerp = CurveHandle.GetLerp();
			if (Lerp < 1.0f)
			{
				BorderColor.A = 1.0f * Lerp;
			}
		}
		return BorderColor;
	}

	TSharedPtr<FFriendsFontStyleService> FontService;
	FSocialStyle FriendStyle;
	FCurveSequence CurveSequence;
	FCurveHandle CurveHandle;
	bool bUseEffects;
	TSharedPtr<FFriendContainerViewModel> ViewModel;
};

TSharedRef<SHeaderButtonToolTip> SHeaderButtonToolTip::New()
{
	return MakeShareable(new SHeaderButtonToolTipImpl());
}

#undef LOCTEXT_NAMESPACE
