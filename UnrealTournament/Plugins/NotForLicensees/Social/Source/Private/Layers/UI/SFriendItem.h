// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FFriendContainerViewModel;

class SFriendItem : public SUserWidget
{
public:
	SLATE_USER_ARGS(SFriendItem) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
		SLATE_ARGUMENT(EPopupMethod, Method)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& FontService, const TSharedRef<class FFriendViewModel>& ViewModel, const TSharedRef<FFriendContainerViewModel>& ContainerViewModel) = 0;
};
