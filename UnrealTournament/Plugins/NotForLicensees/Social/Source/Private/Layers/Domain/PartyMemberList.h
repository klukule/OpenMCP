// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FPartyMemberList
	: public TSharedFromThis<FPartyMemberList>
	, public IFriendList {};

FACTORY(TSharedRef< FPartyMemberList >, FPartyMemberList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FGameAndPartyService> & GamePartyService);
