// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SInGameChat : public SUserWidget
{
public:
	SLATE_USER_ARGS(SInGameChat) {}

		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatChromeViewModel>& InChromeViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService) = 0;
};
