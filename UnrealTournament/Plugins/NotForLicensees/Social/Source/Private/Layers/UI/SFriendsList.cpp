// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendsList.h"
#include "FriendContainerViewModel.h"
#include "FriendViewModel.h"
#include "FriendListViewModel.h"
#include "SFriendItem.h"
#include "SNoneFriendItem.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE "SFriendsList"

class SFriendsListImpl : public SFriendsList
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedRef<FFriendListViewModel>& InViewModel, const TSharedRef<FFriendContainerViewModel>& InContainerViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		FontService = InFontService;
		ContainerViewModel = InContainerViewModel;
		ViewModel = InViewModel;
		ViewModel->OnFriendsListUpdated().AddSP(this, &SFriendsListImpl::RefreshFriendsList);

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SAssignNew(ListContainer, SBorder)
			.Padding(0)
		]);

		RefreshFriendsList();
	}

private:
	void OnListScroll(float InScrollOffsetFraction)
	{
		ContainerViewModel->OnCloseActionMenu().Broadcast();
	}

	void RefreshFriendsList()
	{
		ListContainer->ClearContent();

		ExternalScrollbar = SNew(SScrollBar)
			.Thickness(FVector2D(4, 4))
			.Style(&FriendStyle.ScrollBarStyle)
			.AlwaysShowScrollbar(true);

		TSharedPtr<SScrollBox> ListScrollBox;

		TSharedRef<SWidget> Contents = SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.Padding(0)
				.BorderImage(&FriendStyle.SocialListStyle.FriendsListBackground)
				[
					SAssignNew(ListScrollBox, SScrollBox)
					.OnUserScrolled(this, &SFriendsListImpl::OnListScroll)
					.ExternalScrollbar(ExternalScrollbar.ToSharedRef())
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.Padding(FMargin(10, 20, 10, 20))
			[
				ExternalScrollbar.ToSharedRef()
			];

		AddListSpecificOptions(ListScrollBox.ToSharedRef());

		if (ViewModel->GetListType() == EFriendsDisplayLists::BlockedPlayersDisplay || ViewModel->GetListType() == EFriendsDisplayLists::RecentPlayersDisplay)
		{
			for (const auto& OnlineFriend : ViewModel->GetFriendsList())
			{
				ListScrollBox->AddSlot()
				[
					SNew(SNoneFriendItem, FontService.ToSharedRef(), OnlineFriend.ToSharedRef(), ContainerViewModel.ToSharedRef())
					.FriendStyle(&FriendStyle)
				];
			}
		}
		else
		{
			for (const auto& OnlineFriend : ViewModel->GetFriendsList())
			{
				ListScrollBox->AddSlot()
				[
					SNew(SFriendItem, FontService.ToSharedRef(), OnlineFriend.ToSharedRef(), ContainerViewModel.ToSharedRef())
					.FriendStyle(&FriendStyle)
				];
			}
		}
		ListContainer->SetContent(Contents);
	}

	void AddListSpecificOptions(TSharedRef<SScrollBox> ListScrollBox)
	{
		if (ViewModel->GetListType() == EFriendsDisplayLists::SuggestedFriendsDisplay)
		{
			ListScrollBox->AddSlot()
			[
				SNew(SButton)
				.ButtonStyle(&FriendStyle.SocialListStyle.FriendItemButtonStyle)
				.ContentPadding(20)
				.OnClicked(FOnClicked::CreateSP(this, &SFriendsListImpl::OnImportAll))
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetNormalBoldFont)
					.ColorAndOpacity(FriendStyle.NormalFontStyle.DefaultFontColor)
					.Text(LOCTEXT("ImportAll", "Import All"))
				]
			];
		}
	}

	FReply OnImportAll()
	{
		for (const auto& OnlineFriend : ViewModel->GetFriendsList())
		{
			if (OnlineFriend->CanPerformAction(EFriendActionType::Import))
			{
				OnlineFriend->PerformAction(EFriendActionType::Import);
			}
		}
		return FReply::Handled();
	}


	TSharedPtr<FFriendsFontStyleService> FontService;

	FSocialStyle FriendStyle;
	TSharedPtr<FFriendListViewModel> ViewModel;
	TSharedPtr<FFriendContainerViewModel> ContainerViewModel;
	TSharedPtr<SScrollBar> ExternalScrollbar;
	TSharedPtr<SBorder> ListContainer;
	TSharedPtr<SVerticalBox> List;
};

TSharedRef<SFriendsList> SFriendsList::New()
{
	return MakeShareable(new SFriendsListImpl());
}

#undef LOCTEXT_NAMESPACE
