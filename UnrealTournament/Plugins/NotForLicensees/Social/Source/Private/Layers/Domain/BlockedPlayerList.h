// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FBlockedPlayerList
	: public TSharedFromThis<FBlockedPlayerList>
	, public IFriendList {};

FACTORY(TSharedRef< FBlockedPlayerList >, FBlockedPlayerList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FFriendsService>& FriendsService);
