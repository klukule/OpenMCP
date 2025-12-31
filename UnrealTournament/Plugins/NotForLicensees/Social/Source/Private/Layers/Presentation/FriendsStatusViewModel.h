// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FFriendsStatusViewModel
	: public TSharedFromThis<FFriendsStatusViewModel>
{
public:
	struct FOnlineState
	{
		bool bIsDisplayed;
		FText DisplayText;
		EOnlinePresenceState::Type State;

		FOnlineState(bool InIsDisplayed, FText InDisplayText, EOnlinePresenceState::Type InState)
			: bIsDisplayed(InIsDisplayed)
			, DisplayText(InDisplayText)
			, State(InState) {}
	};

	virtual ~FFriendsStatusViewModel() {}
	virtual EOnlinePresenceState::Type GetOnlineStatus() const = 0;
	virtual void SetOnlineStatus(EOnlinePresenceState::Type OnlineState) = 0;
	virtual const TArray<FOnlineState>& GetStatusList() const = 0;
	virtual FText GetStatusText() const = 0;
};

FACTORY(TSharedRef< FFriendsStatusViewModel >, FFriendsStatusViewModel, const TSharedRef<class FFriendsService>& FriendsService);
