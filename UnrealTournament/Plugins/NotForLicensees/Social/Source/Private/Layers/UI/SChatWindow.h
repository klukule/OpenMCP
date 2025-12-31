// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatWindow : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatWindow) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
		SLATE_ARGUMENT(EPopupMethod, Method)

		SLATE_ATTRIBUTE(FText, ActivationHintText)

	SLATE_END_ARGS()

	virtual void HandleWindowActivated() = 0;
	virtual void HandleWindowDeactivated() = 0;

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatViewModel>& InDisplayViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService) = 0;
};
