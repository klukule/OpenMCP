// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IFriendList.h"

class FClanMemberList
	: public TSharedFromThis<FClanMemberList>
	, public IFriendList {};

FACTORY(TSharedRef< FClanMemberList >, FClanMemberList,
        TSharedRef<class IClanInfo> ClanInfo,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory);
