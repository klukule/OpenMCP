// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FSuggestedFriendsList
	: public TSharedFromThis<FSuggestedFriendsList>
	, public IFriendList {};

FACTORY(TSharedRef< FSuggestedFriendsList >, FSuggestedFriendsList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FFriendsService>& FriendsService);
