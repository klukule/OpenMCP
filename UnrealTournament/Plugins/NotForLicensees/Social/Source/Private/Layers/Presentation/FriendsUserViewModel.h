// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IUserInfo.h"

class FFriendsUserViewModel
	: public TSharedFromThis<FFriendsUserViewModel>
	, public IUserInfo
{
public:
	virtual ~FFriendsUserViewModel() {}
};

FACTORY(TSharedRef< FFriendsUserViewModel >, FFriendsUserViewModel, const TSharedRef<class FFriendsService>& FriendsService, const TSharedRef<class FWebImageService>& WebImageService);
