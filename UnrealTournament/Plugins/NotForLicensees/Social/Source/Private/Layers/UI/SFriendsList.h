// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "FriendViewModel.h"
#include "FriendContainerViewModel.h"

class FFriendContainerViewModel;

class SFriendsList : public SUserWidget
{
public:
	SLATE_USER_ARGS(SFriendsList) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& FontService, const TSharedRef<class FFriendListViewModel>& ViewModel, const TSharedRef<FFriendContainerViewModel>& ContainerViewModel) = 0;
};
