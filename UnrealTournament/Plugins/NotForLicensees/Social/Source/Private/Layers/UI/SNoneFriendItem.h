// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SNoneFriendItem : public SUserWidget
{
public:
	SLATE_USER_ARGS(SNoneFriendItem) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& FontService, const TSharedRef<class FFriendViewModel>& ViewModel, const TSharedRef<class FFriendContainerViewModel>& InContainerViewModel) = 0;
};
