// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatChrome : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatChrome) {}

		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void HandleWindowActivated() = 0;

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatChromeViewModel>& InChromeViewModel, const TSharedRef<FFriendsFontStyleService> InFontService) = 0;
};
