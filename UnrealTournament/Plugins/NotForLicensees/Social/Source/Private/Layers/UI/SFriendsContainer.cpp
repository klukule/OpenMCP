// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendsContainer.h"
#include "FriendContainerViewModel.h"
#include "FriendsFontStyleService.h"

#include "FriendsUserViewModel.h"
#include "FriendListViewModel.h"
#include "ChatSettingsService.h"

#include "SFriendsList.h"
#include "SFriendsListHeader.h"
#include "SFilterFriendsListMenu.h"
#include "SOnlineStatusMenu.h"
#include "SAddFriendMenu.h"
#include "SFriendsListSettingsMenu.h"
#include "SOnlinePresenceWidget.h"
#include "SConfirmation.h"

#include "SHeaderButtonToolTip.h"
#include "SFriendsToolTip.h"

#define LOCTEXT_NAMESPACE "SFriendsContainer"

namespace EFriendListButtons
{
	enum Type
	{
		Status_Button,
		Add_Button,
		Settings_Button
	};
};

class SHeaderButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SHeaderButton) {}
		SLATE_ARGUMENT(TSharedPtr<SWidget>, ButtonContent)
		SLATE_ARGUMENT(TSharedPtr<SHeaderButtonToolTip>, ButtonTooltip)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs)
	{
		ButtonContent = InArgs._ButtonContent;
		ButtonTooltip = InArgs._ButtonTooltip;

		this->ChildSlot
		[
			SAssignNew(MenuAnchor, SMenuAnchor)
			.Placement(MenuPlacement_CenteredBelowAnchor)
			.MenuContent(ButtonTooltip.ToSharedRef())
			.UseApplicationMenuStack(false)
			[
				ButtonContent.ToSharedRef()
			]
		];
	}

	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		MenuAnchor->SetIsOpen(true);
		ButtonTooltip->PlayIntroAnim();
	}

	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override
	{
		MenuAnchor->SetIsOpen(false);
	}

private:
	TSharedPtr<SWidget> ButtonContent;
	TSharedPtr<SHeaderButtonToolTip> ButtonTooltip;
	TSharedPtr<SMenuAnchor> MenuAnchor;
};

class SFriendsContainerImpl : public SFriendsContainer
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService> InFontService, const TSharedRef<FChatSettingsService>& InSettingsService, const TSharedRef<FFriendContainerViewModel>& InViewModel)
	{
		FontService = InFontService;
		SettingsService = InSettingsService;
		ViewModel = InViewModel;
		FriendStyle = *InArgs._FriendStyle;
		bUseEffects = true;

		ActiveList = EFriendsDisplayLists::DefaultDisplay;
		AnimTime = 0.2f;

		SettingsService->OnChatSettingStateUpdated().AddSP(this, &SFriendsContainerImpl::SettingUpdated);

		CurveHandle = CurveSequence.AddCurve(0, AnimTime);

		for (int32 ListIndex = 0; ListIndex < EFriendsDisplayLists::MAX_None; ListIndex++)
		{
			ListViewModels.Add(ViewModel->GetFriendListViewModel((EFriendsDisplayLists::Type)ListIndex));
			ListViewModels[ListIndex]->OnFriendsListUpdated().AddSP(this, &SFriendsContainerImpl::ListRefreshed);
		}

		EVisibility ClanVisibility = FParse::Param(FCommandLine::Get(), TEXT("ShowClans")) ? EVisibility::Visible : EVisibility::Collapsed;

		TSharedPtr<SOverlay> MenuOverlay;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SAssignNew(MenuOverlay, SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.Padding(0)
				.BorderImage(&FriendStyle.SocialListStyle.FriendsContainerBackground)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.SocialListStyle.HeaderButtonMargin)
						[
							SNew(SHeaderButton)
							.ButtonContent(GetStatusWidget())
							.ButtonTooltip(SNew(SHeaderButtonToolTip, FontService.ToSharedRef(), ViewModel.ToSharedRef())
							.Visibility(EVisibility::HitTestInvisible)
							.ShowStatus(true)
							.FriendStyle(&FriendStyle)
							.Tip(LOCTEXT("ChangeStatus", "Online Status")))
						]
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.SocialListStyle.HeaderButtonMargin)
						[
							SNew(SHeaderButton)
							.ButtonContent(GetAddFriendWidget())
							.ButtonTooltip(SNew(SHeaderButtonToolTip, FontService.ToSharedRef(), ViewModel.ToSharedRef())
							.Visibility(EVisibility::HitTestInvisible)
							.ShowStatus(false)
							.FriendStyle(&FriendStyle)
							.Tip(LOCTEXT("AddFriendTip", "Add Friend")))
						]
						+ SHorizontalBox::Slot()
						.Padding(FriendStyle.SocialListStyle.HeaderButtonMargin)
						[
							SNew(SHeaderButton)
							.ButtonContent(GetSettingsWidget())
							.ButtonTooltip(SNew(SHeaderButtonToolTip, FontService.ToSharedRef(), ViewModel.ToSharedRef())
							.Visibility(EVisibility::HitTestInvisible)
							.ShowStatus(false)
							.FriendStyle(&FriendStyle)
							.Tip(LOCTEXT("SocialSettingsTip", "Social Settings")))
						]
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					.Padding(FriendStyle.SocialListStyle.FriendsListMargin)
					[
						GetGlobalChatWidget()
					]
					+ SVerticalBox::Slot()
					[
						GetFriendsListWidget()
					]
				]
			]
			+ SOverlay::Slot()
			.Expose(MenuSlot)
			+ SOverlay::Slot()
			[
				SAssignNew(ConfirmationMenu, SConfirmation, ViewModel.ToSharedRef(), FontService.ToSharedRef())
				.FriendStyle(&FriendStyle)
				.Visibility(ViewModel.ToSharedRef(), &FFriendContainerViewModel::GetConfirmVisibility)
			]
		]);
	}

private:
	FSlateColor GetButtonContentColor(TSharedPtr<SButton> Button)
	{
		if (Button->IsHovered())
		{
			return FriendStyle.SocialListStyle.ButtonHoverContentColor;
		}
		return FriendStyle.SocialListStyle.ButtonContentColor;
	}

	TSharedRef<SWidget> GetGlobalChatWidget()
	{
		TSharedPtr<SImage> ButtonImage = SNew(SImage)
			.Image(&FriendStyle.SocialListStyle.GlobalChatIcon);

		TSharedPtr<SButton> Button = SNew(SButton)
			.Visibility(this, &SFriendsContainerImpl::DisplayGlobalChat)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ContentPadding(FriendStyle.SocialListStyle.HeaderButtonContentMargin)
			.VAlign(VAlign_Center)
			.OnClicked(this, &SFriendsContainerImpl::OnGlobalChatButtonClicked);

		TSharedPtr<SHorizontalBox> ButtonContent = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.Padding(35, 0, 15, 0)
			.VAlign(VAlign_Center)
			.HAlign(HAlign_Center)
			.AutoWidth()
			[
				ButtonImage.ToSharedRef()
			]
			+ SHorizontalBox::Slot()
			.VAlign(VAlign_Center)
			.HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("GlobalChat", "Fortnite Global Chat"))
				.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalFont)
				.ColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsContainerImpl::GetButtonContentColor, Button)))
			];

		Button->SetContent(ButtonContent.ToSharedRef());

		return Button.ToSharedRef();;
	}

	TSharedRef<SWidget> GetStatusWidget()
	{
		TSharedPtr<SOnlinePresenceWidget> ButtonImage = SNew(SOnlinePresenceWidget, ViewModel.ToSharedRef())
			.ColorAndOpacity(FLinearColor::White)
			.FriendStyle(&FriendStyle);

		TSharedPtr<SButton> Button = SNew(SButton)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ContentPadding(FriendStyle.SocialListStyle.HeaderButtonContentMargin)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(this, &SFriendsContainerImpl::HandleStatusButtonClicked)
			[
				ButtonImage.ToSharedRef()
			];

		ButtonImage->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsContainerImpl::GetButtonContentColor, Button)));

		return Button.ToSharedRef();
	}

	TSharedRef<SWidget> GetSettingsWidget()
	{
		TSharedPtr<SImage> ButtonImage = SNew(SImage)
			.Image(&FriendStyle.SocialListStyle.SettingsBrush);

		TSharedPtr<SButton> Button = SNew(SButton)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ContentPadding(FriendStyle.SocialListStyle.HeaderButtonContentMargin)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(this, &SFriendsContainerImpl::HandleSettingsButtonClicked)
			[
				ButtonImage.ToSharedRef()
			];

		ButtonImage->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsContainerImpl::GetButtonContentColor, Button)));

		return Button.ToSharedRef();
	}

	TSharedRef<SWidget> GetAddFriendWidget()
	{
		TSharedPtr<SImage> ButtonImage = SNew(SImage)
			.Image(&FriendStyle.SocialListStyle.AddFriendButtonContentBrush);

		TSharedPtr<SButton> Button = SNew(SButton)
			.ButtonStyle(&FriendStyle.SocialListStyle.HeaderButtonStyle)
			.ContentPadding(FriendStyle.SocialListStyle.HeaderButtonContentMargin)
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.OnClicked(this, &SFriendsContainerImpl::HandleAddFriendButtonClicked)
			[
				SNew(SBox)
				.WidthOverride(FriendStyle.SocialListStyle.UserPresenceImageSize.X)
				.HeightOverride(FriendStyle.SocialListStyle.UserPresenceImageSize.Y)
				[
					ButtonImage.ToSharedRef()
				]
			];

		ButtonImage->SetColorAndOpacity(TAttribute<FSlateColor>::Create(TAttribute<FSlateColor>::FGetter::CreateSP(this, &SFriendsContainerImpl::GetButtonContentColor, Button)));

		return Button.ToSharedRef();
	}

	TSharedRef<SWidget> GetFriendsListWidget()
	{
		SAssignNew(Lists, SVerticalBox);
		CreateLists();
		return Lists.ToSharedRef();
	}

	void ListRefreshed()
	{
		if (ListViewModels[ActiveList]->GetListCount() == 0)
		{
			ActiveList = EFriendsDisplayLists::DefaultDisplay;
		}
	}

	void CreateLists()
	{
		Lists->ClearChildren();
		Lists->AddSlot()
		     .AutoHeight()
		     .Padding(FriendStyle.SocialListStyle.FriendsListNoFriendsMargin)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("NoFriendsNotice", "Press the Plus Button to add friends."))
			.Font(FriendStyle.NormalFontStyle.FontNormal)
			.ColorAndOpacity(FLinearColor::White)
			.Visibility(this, &SFriendsContainerImpl::NoFriendsNoticeVisibility)
		];

		for (int32 ListIndex = 0; ListIndex < EFriendsDisplayLists::MAX_None; ++ListIndex)
		{
			TSharedPtr<SFriendsListHeader> NewList;

			Lists->AddSlot()
			     .AutoHeight()
			     .Padding(FriendStyle.SocialListStyle.FriendsListMargin)
			[
				SAssignNew(NewList, SFriendsListHeader, FontService.ToSharedRef(), ListViewModels[ListIndex].ToSharedRef())
				.FriendStyle(&FriendStyle)
				.Visibility(this, &SFriendsContainerImpl::GetListHeaderVisibility, EFriendsDisplayLists::Type(ListIndex))
			];

			Lists->AddSlot()
			     .Padding(FriendStyle.SocialListStyle.FriendsListMargin)
			[
				SNew(SFriendsList, FontService.ToSharedRef(), ListViewModels[ListIndex].ToSharedRef(), ViewModel.ToSharedRef())
				.FriendStyle(&FriendStyle)
				.Visibility(this, &SFriendsContainerImpl::GetListVisibility, EFriendsDisplayLists::Type(ListIndex))
			];

			NewList->OnVisibilityChanged().AddSP(this, &SFriendsContainerImpl::ToggleVisibleList);
			ListHeaders.Add(NewList);
		}
		ToggleVisibleList(EFriendsDisplayLists::DefaultDisplay);
		ToggleVisibleList(EFriendsDisplayLists::DefaultDisplay);
	}

	TSharedPtr<SToolTip> CreateAddFriendToolTip()
	{
		const FText AddFriendToolTipText = LOCTEXT("FriendContain_AddFriendToolTip", "Add friend by account name or email");
		return SNew(SFriendsToolTip)
			.DisplayText(AddFriendToolTipText)
			.BackgroundImage(&FriendStyle.SocialListStyle.FriendsContainerBackground);
	}

	TSharedPtr<SToolTip> CreateGlobalChatToolTip()
	{
		const FText GlobalChatToolTipText = LOCTEXT("FriendContain_GlobalChatToolTip", "Fortnite Global Chat");
		return SNew(SFriendsToolTip)
			.DisplayText(GlobalChatToolTipText)
			.BackgroundImage(&FriendStyle.SocialListStyle.FriendsContainerBackground);
	}

	FText GetDisplayName() const
	{
		return FText::FromString(ViewModel->GetName());
	}

	TOptional<FSlateRenderTransform> GetSubMenuRenderTransform() const
	{
		TOptional<FSlateRenderTransform> LocalRenderTransform;
		float Lerp = CurveHandle.GetLerp();
		const float AnimOffset = 250;
		if (Lerp < 1.0f)
		{
			float XOffset = AnimOffset - (AnimOffset * Lerp);
			LocalRenderTransform = TransformCast<FSlateRenderTransform>(FTransform2D(FVector2D(XOffset, 0.f)));
		}
		return LocalRenderTransform;
	}


	float GetContentOpacity() const
	{
		if (bUseEffects)
		{
			return CurveHandle.GetLerp();
		}

		return 1.0f;
	}

	void OnCloseSubMenu()
	{
		CurveSequence.PlayReverse(AsShared());
		if (TickerHandle.IsValid())
		{
			FTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		}
		TickerHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &SFriendsContainerImpl::CloseComplete), AnimTime);
	}

	bool CloseComplete(float Tick)
	{
		MenuSlot->DetachWidget();
		TickerHandle.Reset();
		return false;
	}

	FReply HandleStatusButtonClicked()
	{
		if (!StatusMenu.IsValid())
		{
			SAssignNew(StatusMenu, SOnlineStatusMenu, ViewModel.ToSharedRef(), FontService.ToSharedRef())
			.RenderTransform(this, &SFriendsContainerImpl::GetSubMenuRenderTransform)
			.FriendStyle(&FriendStyle)
			.Opacity(this, &SFriendsContainerImpl::GetContentOpacity);

			StatusMenu->OnCloseEvent().AddSP(this, &SFriendsContainerImpl::OnCloseSubMenu);
		}

		MenuSlot->DetachWidget();
		MenuSlot->AttachWidget(StatusMenu.ToSharedRef());
		CurveSequence.Play(AsShared());
		StatusMenu->Initialize();
		return FReply::Handled();
	}

	FReply HandleSettingsButtonClicked()
	{
		if (!SettingsMenu.IsValid())
		{
			SAssignNew(SettingsMenu, SFriendsListSettingsMenu, SettingsService.ToSharedRef(), FontService.ToSharedRef())
			.RenderTransform(this, &SFriendsContainerImpl::GetSubMenuRenderTransform)
			.FriendStyle(&FriendStyle)
			.Opacity(this, &SFriendsContainerImpl::GetContentOpacity);

			SettingsMenu->OnCloseEvent().AddSP(this, &SFriendsContainerImpl::OnCloseSubMenu);
		}

		MenuSlot->DetachWidget();
		MenuSlot->AttachWidget(SettingsMenu.ToSharedRef());
		CurveSequence.Play(AsShared());
		SettingsMenu->Initialize();
		return FReply::Handled();
	}

	FReply HandleAddFriendButtonClicked()
	{
		if (!AddFriendMenu.IsValid())
		{
			SAssignNew(AddFriendMenu, SAddFriendMenu, ViewModel.ToSharedRef(), FontService.ToSharedRef())
			.RenderTransform(this, &SFriendsContainerImpl::GetSubMenuRenderTransform)
			.FriendStyle(&FriendStyle)
			.Opacity(this, &SFriendsContainerImpl::GetContentOpacity);

			AddFriendMenu->OnCloseEvent().AddSP(this, &SFriendsContainerImpl::OnCloseSubMenu);
		}
		MenuSlot->DetachWidget();
		MenuSlot->AttachWidget(AddFriendMenu.ToSharedRef());
		CurveSequence.Play(AsShared());
		AddFriendMenu->Initialize();
		return FReply::Handled();
	}

	FReply HandleBackButtonClicked()
	{
		FSlateApplication::Get().DismissMenuByWidget(AsShared());
		return FReply::Handled();
	}

	void OnFilterList(const FText& FilterText)
	{
		ListViewModels[ActiveList]->SetListFilter(FilterText);
	}

	EVisibility GetGlobalVisibility() const
	{
		return ViewModel->GetGlobalChatButtonVisibility();
	}

	EVisibility NoFriendsNoticeVisibility() const
	{
		for (auto& ListViewModel : ListViewModels)
		{
			if (ListViewModel->GetListVisibility() == EVisibility::Visible)
			{
				return EVisibility::Collapsed;
			}
		}
		return EVisibility::Visible;
	}

	FReply OnGlobalChatButtonClicked()
	{
		ViewModel->DisplayGlobalChatWindow();
		return FReply::Handled();
	}

	EVisibility DisplayGlobalChat() const
	{
		return ViewModel->GetGlobalChatButtonVisibility();
	}

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		return FReply::Handled();
	}

private:
	void SettingUpdated(EChatSettingsType::Type Setting, bool NewState)
	{
		if (ActiveList != EFriendsDisplayLists::MAX_None)
		{
			if (ListViewModels[ActiveList]->IsEnabled() == false)
			{
				ActiveList = EFriendsDisplayLists::DefaultDisplay;
			}
		}
	}

	EVisibility GetListHeaderVisibility(EFriendsDisplayLists::Type ListType) const
	{
		EVisibility HeaderVis = ListViewModels[ListType]->GetListVisibility();
		if (HeaderVis != EVisibility::Visible)
		{
			return EVisibility::Collapsed;
		}
		return ListViewModels[ListType]->IsEnabled() ? EVisibility::Visible : EVisibility::Collapsed;
	}

	EVisibility GetListVisibility(EFriendsDisplayLists::Type ListType) const
	{
		if (ListType == ActiveList)
		{
			return EVisibility::Visible;
		}
		return EVisibility::Collapsed;
	}

	void ToggleVisibleList(EFriendsDisplayLists::Type ListType)
	{
		if (ListType == ActiveList)
		{
			for (int ListIndex = 0; ListIndex < EFriendsDisplayLists::MAX_None; ++ListIndex)
			{
				if (ListViewModels[ListIndex]->IsEnabled() && ListViewModels[ListIndex]->GetListCount() > 0)
				{
					if (ListIndex != ActiveList)
					{
						ListType = EFriendsDisplayLists::Type(ListIndex);
						if (ListIndex > ActiveList)
						{
							break;
						}
					}
				}
			}
		}
		if (ListType != ActiveList)
		{
			ListHeaders[ActiveList]->SetHighlighted(false);
			ActiveList = ListType;
			ListHeaders[ActiveList]->SetHighlighted(true);
		}
	}

	TSharedPtr<FFriendsFontStyleService> FontService;
	TSharedPtr<FChatSettingsService> SettingsService;
	TSharedPtr<FFriendContainerViewModel> ViewModel;
	TArray<TSharedPtr<FFriendListViewModel>> ListViewModels;
	FSocialStyle FriendStyle;
	TSharedPtr<SVerticalBox> Lists;
	TArray<TSharedPtr<SFriendsListHeader>> ListHeaders;
	TArray<TSharedPtr<SButton>> Buttons;
	EFriendsDisplayLists::Type ActiveList;
	SOverlay::FOverlaySlot* MenuSlot;
	TSharedPtr<SOnlineStatusMenu> StatusMenu;
	TSharedPtr<SAddFriendMenu> AddFriendMenu;
	TSharedPtr<SFriendsListSettingsMenu> SettingsMenu;
	TSharedPtr<SFilterFriendsListMenu> FilterMenu;
	TSharedPtr<SConfirmation> ConfirmationMenu;
	bool bUseEffects;
	float AnimTime;
	FCurveSequence CurveSequence;
	FCurveHandle CurveHandle;
	FDelegateHandle TickerHandle;
};

TSharedRef<SFriendsContainer> SFriendsContainer::New()
{
	return MakeShareable(new SFriendsContainerImpl());
}

#undef LOCTEXT_NAMESPACE
