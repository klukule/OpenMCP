// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FFriendsViewModel;

class SOnlineStatusMenu : public SUserWidget
{
public:
	SLATE_USER_ARGS(SOnlineStatusMenu) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FFriendContainerViewModel>& FriendsViewModel, const TSharedRef<FFriendsFontStyleService> InFontService) {}

	virtual void Initialize() = 0;

	DECLARE_EVENT(SOnlineStatusMenu, FOnCloseEvent);

	virtual FOnCloseEvent& OnCloseEvent() = 0;
};
