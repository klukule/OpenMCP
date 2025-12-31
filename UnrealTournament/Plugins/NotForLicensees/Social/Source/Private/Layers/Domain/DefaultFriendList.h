// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FDefaultFriendList
	: public TSharedFromThis<FDefaultFriendList>
	, public IFriendList {};

FACTORY(TSharedRef< FDefaultFriendList >, FDefaultFriendList,
        EFriendsDisplayLists::Type ListType,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FFriendsService> & FriendsService,
        const TSharedRef<class FChatSettingsService> & SettingsService);
