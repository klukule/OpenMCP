// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatChromeTabQuickSettings : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatChromeTabQuickSettings) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
		SLATE_ARGUMENT(EChatMessageType::Type, ChatType)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatChromeTabViewModel>& InChromeTabViewModel) = 0;
};
