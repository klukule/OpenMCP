// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FRecentPlayerList
	: public TSharedFromThis<FRecentPlayerList>
	, public IFriendList {};

FACTORY(TSharedRef< FRecentPlayerList >, FRecentPlayerList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FFriendsService>& FriendsService);
