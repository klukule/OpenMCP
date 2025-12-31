// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendItemToolTip.h"

#include "FriendsFontStyleService.h"
#include "FriendViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SFriendItemToolTipImpl : public SFriendItemToolTip
{
public:
	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService> InFontService, const TSharedRef<FFriendViewModel>& InFriendViewModel)
	{
		FontService = InFontService;
		FriendStyle = *InArgs._FriendStyle;
		FriendViewModel = InFriendViewModel;
		FFriendViewModel* ViewModelPtr = FriendViewModel.Get();
		bUseEffects = false; 

		const float AnimTimePerItem = 0.3f;
		const float AnimStartDelay = 0.25f;

		if (bUseEffects)
		{
			CurveHandle = CurveSequence.AddCurve(AnimStartDelay, AnimTimePerItem);
		}

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SBorder)
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Center)
			.Padding(FriendStyle.SocialListStyle.FriendTipMargin)
			.BorderImage(&FriendStyle.SocialListStyle.FriendsListBackground)
			.BorderBackgroundColor(this, &SFriendItemToolTipImpl::GetContentColor)
			[
				SNew(SGridPanel)
				+ SGridPanel::Slot(0, 0)
				.Padding(FriendStyle.SocialListStyle.FriendTipStatusMargin)
				.VAlign(VAlign_Center)
				.HAlign(HAlign_Center)
				[
					SNew(SImage)
					.Image(this, &SFriendItemToolTipImpl::GetStatusBrush)
					.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetContentColor)
				]
				+ SGridPanel::Slot(1, 0)
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
					.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetContentColor)
					.Text(this, &SFriendItemToolTipImpl::GetFriendName)
				]
				+ SGridPanel::Slot(1, 1)
				.VAlign(VAlign_Center)
				[
					SNew(SBox)
					.Padding(FriendStyle.SocialListStyle.FriendTipPresenceMargin)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						[
							SNew(SBox)
							.Padding(FriendStyle.SocialListStyle.FriendItemPlatformMargin)
							[
								SNew(SImage)
								.Image(this, &SFriendItemToolTipImpl::GetPlatformBrush, false)
								.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetContentColor)
							]
						]
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.SocialListStyle.FriendItemTextScrollerMargin)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
							.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetDullContentColor)
							.Text(ViewModelPtr, &FFriendViewModel::GetFriendLocation)
						]
					]
				]
				+ SGridPanel::Slot(1, 2)
				.VAlign(VAlign_Center)
				.Padding(FriendStyle.SocialListStyle.FriendTipSeperatorMargin)
				[
					SNew(SSeparator)
					.SeparatorImage(&FriendStyle.SocialListStyle.PresenceSeperatorBrush)
					.Thickness(FriendStyle.SocialListStyle.PresenceSeperatorThickness)
					.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetDullContentColor)
				]
				+ SGridPanel::Slot(1, 3)
				.VAlign(VAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.HAlign(HAlign_Center)
					[
						SNew(SBox)
						.Padding(FriendStyle.SocialListStyle.FriendItemPlatformMargin)
						[
							SNew(SImage)
							.Image(this, &SFriendItemToolTipImpl::GetPlatformBrush, true)
							.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetContentColor)
						]
					]
					+ SHorizontalBox::Slot()
					.Padding(FriendStyle.SocialListStyle.FriendItemTextScrollerMargin)
					.VAlign(VAlign_Center)
					[
						SNew(STextBlock)
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
						.ColorAndOpacity(this, &SFriendItemToolTipImpl::GetDullContentColor)
						.Text(this, &SFriendItemToolTipImpl::GetAlternateName)
					]
				]
			]
		]);
	}

	FText GetFriendName() const
	{
		return FText::FromString(FriendViewModel->GetName());
	}

	FText GetAlternateName() const
	{
		return FText::FromString(FriendViewModel->GetAlternateName());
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

	const FSlateBrush* GetPlatformBrush(bool bAlternate) const
	{
		if ((FriendViewModel->IsPlayerOnPC() && bAlternate) ||
			(!FriendViewModel->IsPlayerOnPC() && !bAlternate))
		{
			return &FriendStyle.SocialListStyle.ConsoleIconBrush;
		}
		else
		{
			return &FriendStyle.SocialListStyle.EpicIconBrush;
		}
	}


	virtual void PlayIntroAnim() override
	{
		if (bUseEffects)
		{
			if (!FriendViewModel->GetAlternateName().IsEmpty())
			{
				CurveSequence.Play(AsShared());
			}
			else
			{
				CurveSequence.JumpToStart();
				CurveSequence.Pause();
			}
		}
	}

	virtual bool HasTip() override
	{
		return !FriendViewModel->GetAlternateName().IsEmpty();
	}

private:
	virtual FSlateColor GetContentColor() const override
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
		FLinearColor BorderColor = FriendStyle.NormalFontStyle.DefaultDullFontColor;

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
	TSharedPtr<FFriendViewModel> FriendViewModel;
	FSocialStyle FriendStyle;
	bool bUseEffects;
	FCurveSequence CurveSequence;
	FCurveHandle CurveHandle;
};

TSharedRef<SFriendItemToolTip> SFriendItemToolTip::New()
{
	return MakeShareable(new SFriendItemToolTipImpl());
}

#undef LOCTEXT_NAMESPACE
