// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SActionMenu.h"
#include "FriendsFontStyleService.h"
#include "FriendViewModel.h"
#include "FriendContainerViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SActionMenuImpl : public SActionMenu
{
public:
	const float MenuWidth = 150;

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedPtr<FFriendContainerViewModel> InContainerViewModel)
	{
		FontService = InFontService;
		FriendStyle = *InArgs._FriendStyle;
		bUseEffects = false;

		ContainerViewModel = InContainerViewModel;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SNew(SBorder)
			.BorderImage(&FriendStyle.SocialListStyle.FriendsContainerBackground)
			.BorderBackgroundColor(FriendStyle.SocialListStyle.ActionMenuBackgroundColor)
			[
				SAssignNew(ActionsContainer, SVerticalBox)
			]
		]);

		GenerateActions();
	}

	virtual void SetFriendViewModel(const TSharedRef<FFriendViewModel>& InFriendViewModel) override
	{
		FriendViewModel = InFriendViewModel;

		ActionsContainer->ClearChildren();
		CurveHandles.Empty();
		ActionItems.Empty();

		TArray<EFriendActionType::Type> Actions;
		FriendViewModel->EnumerateActions(Actions);
		for (const auto& FriendAction : Actions)
		{
			if (FriendAction == EFriendActionType::Chat && !FriendViewModel->CanPerformAction(EFriendActionType::Chat))
			{
				ActionItems.AddItem(FriendAction, LOCTEXT("ChatUnavailable", "Whisper Unavailable"), nullptr, FName(*EFriendActionType::ToText(FriendAction).ToString()), FriendViewModel->CanPerformAction(FriendAction));
			}
			else
			{
				ActionItems.AddItem(FriendAction, EFriendActionType::ToText(FriendAction), nullptr, FName(*EFriendActionType::ToText(FriendAction).ToString()), FriendViewModel->CanPerformAction(FriendAction));
			}
		}

		GenerateActions();
	}

	virtual void PlayIntroAnim() override
	{
		if (bUseEffects)
		{
			CurveSequence.Play(AsShared());
		}
	}

	virtual float GetMenuWidth() const override
	{
		return MenuWidth;
	}

private:
	bool IsActionEnabled(EFriendActionType::Type FriendActionType) const
	{
		return FriendViewModel->CanPerformAction(FriendActionType);
	}

	void GenerateActions()
	{
		const float AnimTimePerItem = 0.2f;
		const float AnimStartDelay = 0.02f;
		int AnimIndex = 0;
		ActionsContainer->ClearChildren();

		for (SActionMenu::FActionData ActionData : ActionItems)
		{
			TSharedPtr<SButton> ActionButton;
			if (bUseEffects)
			{
				FCurveHandle CurveHandle = CurveSequence.AddCurve((AnimIndex) * AnimStartDelay, AnimTimePerItem);
				CurveHandles.Add(CurveHandle);

				ActionButton = SNew(SButton)
					.ContentPadding(FMargin(40, 30))
					.IsEnabled(this, &SActionMenuImpl::IsActionEnabled, ActionData.ActionType)
					.ButtonStyle(&FriendStyle.SocialListStyle.FriendListActionButtonStyle)
					.RenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::Create(TAttribute<TOptional<FSlateRenderTransform>>::FGetter::CreateSP(this, &SActionMenuImpl::GetRenderTransform, AnimIndex)))
					.OnClicked(FOnClicked::CreateSP(this, &SActionMenuImpl::OnActionClicked, ActionData))
					.ButtonColorAndOpacity(this, &SActionMenuImpl::GetContentColor, AnimIndex)
					[
						SNew(STextBlock)
						.ColorAndOpacity(this, &SActionMenuImpl::GetContentColor, AnimIndex)
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
						.Text(ActionData.EntryText)
					];
			}
			else
			{
				ActionButton = SNew(SButton)
					.ContentPadding(FMargin(40, 30))
					.IsEnabled(ActionData.bIsEnabled)
					.ButtonStyle(&FriendStyle.SocialListStyle.FriendListActionButtonStyle)
					.OnClicked(FOnClicked::CreateSP(this, &SActionMenuImpl::OnActionClicked, ActionData))
					[
						SNew(STextBlock)
						.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
						.ColorAndOpacity(FLinearColor::White)
						.Text(ActionData.EntryText)
					];
			}

			ActionsContainer->AddSlot()
			                .AutoHeight()
			[
				ActionButton.ToSharedRef()
			];

			AnimIndex++;
		}
	}

	TOptional<FSlateRenderTransform> GetRenderTransform(int32 AnimIndex) const
	{
		TOptional<FSlateRenderTransform> LocalRenderTransform;
		float Lerp = CurveHandles[AnimIndex].GetLerp();
		const float AnimOffset = 100;
		if (Lerp < 1.0f)
		{
			float YOffset = AnimOffset - (AnimOffset * Lerp);
			LocalRenderTransform = TransformCast<FSlateRenderTransform>(FTransform2D(FVector2D(0.f, YOffset)));
		}
		return LocalRenderTransform;
	}

	FSlateColor GetContentColor(int32 AnimIndex) const
	{
		FLinearColor BorderColor = FLinearColor::White;
		float Lerp = CurveHandles[AnimIndex].GetLerp();
		if (Lerp < 1.0f)
		{
			BorderColor.A = 1.0f * Lerp;
		}
		return BorderColor;
	}

	FReply OnActionClicked(SActionMenu::FActionData ActionData)
	{
		if (ActionData.ActionType == EFriendActionType::RemoveFriend ||
			ActionData.ActionType == EFriendActionType::BlockPlayerRequest ||
			(ActionData.ActionType == EFriendActionType::JoinGame && FriendViewModel->IsInGameSession()))
		{
			FriendViewModel->SetPendingAction(ActionData.ActionType);

			FText Description = LOCTEXT("Sure", "Are you sure?");
			if (ActionData.ActionType == EFriendActionType::RemoveFriend)
			{
				Description = FText::Format(LOCTEXT("RemoveFriend", "Remove {0} from friends list."), FText::FromString(FriendViewModel->GetName()));
			}
			if (ActionData.ActionType == EFriendActionType::JoinGame)
			{
				Description = FText::Format(LOCTEXT("Join", "Join {0}."), FText::FromString(FriendViewModel->GetName()));
			}
			if (ActionData.ActionType == EFriendActionType::BlockPlayerRequest)
			{
				Description = FText::Format(LOCTEXT("Block", "Block {0}."), FText::FromString(FriendViewModel->GetName()));
			}

			if (ContainerViewModel.IsValid())
			{
				ContainerViewModel->OpenConfirmDialog(Description, FriendViewModel);
			}
		}
		else
		{
			FriendViewModel->PerformAction(ActionData.ActionType);
		}
		FSlateApplication::Get().DismissMenuByWidget(AsShared());
		return FReply::Handled();
	}

	TSharedPtr<FFriendsFontStyleService> FontService;

	TSharedPtr<FFriendViewModel> FriendViewModel;
	TSharedPtr<FFriendContainerViewModel> ContainerViewModel;
	TSharedPtr<SVerticalBox> ActionsContainer;
	SActionMenu::FActionsArray ActionItems;
	FSocialStyle FriendStyle;
	bool bUseEffects;

	FCurveSequence CurveSequence;
	TArray<FCurveHandle> CurveHandles;
};

TSharedRef<SActionMenu> SActionMenu::New()
{
	return MakeShareable(new SActionMenuImpl());
}

#undef LOCTEXT_NAMESPACE
