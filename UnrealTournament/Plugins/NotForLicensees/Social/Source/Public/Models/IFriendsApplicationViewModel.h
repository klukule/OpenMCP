// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IFriendsApplicationViewModel
{
public:
	virtual bool IsAppJoinable() = 0;

	virtual bool IsAppEntitlementGranted() = 0;
	virtual void LaunchFriendApp(const FString& Commandline) = 0;
};
