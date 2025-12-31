// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FGameInviteList
	: public TSharedFromThis<FGameInviteList>
	, public IFriendList {};

FACTORY(TSharedRef< FGameInviteList >, FGameInviteList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FGameAndPartyService> & GamePartyInviteService);
