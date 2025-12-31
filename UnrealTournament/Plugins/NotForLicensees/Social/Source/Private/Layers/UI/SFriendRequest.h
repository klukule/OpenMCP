// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SFriendRequest : public SUserWidget
{
public:
	SLATE_USER_ARGS(SFriendRequest) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FFriendContainerViewModel>& ViewModel) = 0;
};
