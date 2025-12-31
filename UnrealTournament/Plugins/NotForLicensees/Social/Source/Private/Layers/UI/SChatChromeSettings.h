// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatChromeSettings : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatChromeSettings) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
		SLATE_ARGUMENT(TArray<EChatSettingsType::Type>, Settings)
		SLATE_ATTRIBUTE(float, Opacity)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedPtr<class FChatSettingsViewModel> SettingsViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService) = 0;
};
