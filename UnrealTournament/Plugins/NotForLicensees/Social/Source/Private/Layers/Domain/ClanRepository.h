// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IClanRepository
{
public:
	virtual void EnumerateClanList(TArray<TSharedRef<class IClanInfo>>& OUTClanList) = 0;

	DECLARE_EVENT(IClanRepository, FOnClanListUpdated)

	virtual FOnClanListUpdated& OnClanListUpdated() = 0;

	DECLARE_EVENT(IClanRepository, FOnClanJoined)

	virtual FOnClanJoined& OnClanJoined() = 0;

	DECLARE_EVENT(IClanRepository, FOnClanLeft)

	virtual FOnClanLeft& OnClanLeft() = 0;
};

FACTORY(TSharedRef<IClanRepository>, FClanRepository)
