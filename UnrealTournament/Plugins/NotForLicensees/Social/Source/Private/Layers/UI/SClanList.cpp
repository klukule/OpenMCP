// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SClanList.h"
#include "SClanItem.h"
#include "ClanListViewModel.h"

#define LOCTEXT_NAMESPACE ""

class SClanListImpl : public SClanList
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FClanListViewModel>& InViewModel)
	{
		FriendStyle = *InArgs._FriendStyle;
		ViewModel = InViewModel;
		MenuMethod = InArgs._Method;

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SAssignNew(ClanContents, SVerticalBox)
		]);

		RefreshClanList();
	}

private:
	void RefreshClanList()
	{
		ClanContents->ClearChildren();

		for (const auto& ClanItem : ViewModel->GetClanList())
		{
			ClanContents->AddSlot()
			            .AutoHeight()
			            .VAlign(VAlign_Center)
			[
				SNew(SClanItem, ClanItem)
				.FriendStyle(&FriendStyle)
				.Method(MenuMethod)
			];
		}
	}

	FSocialStyle FriendStyle;
	TSharedPtr<FClanListViewModel> ViewModel;
	TSharedPtr<SVerticalBox> ClanContents;
	EPopupMethod MenuMethod;
};

TSharedRef<SClanList> SClanList::New()
{
	return MakeShareable(new SClanListImpl());
}

#undef LOCTEXT_NAMESPACE
