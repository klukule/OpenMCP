// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FTeamMemberList
	: public TSharedFromThis<FTeamMemberList>
	, public IFriendList {};

FACTORY(TSharedRef< FTeamMemberList >, FTeamMemberList,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FGameAndPartyService> & GamePartyService);
