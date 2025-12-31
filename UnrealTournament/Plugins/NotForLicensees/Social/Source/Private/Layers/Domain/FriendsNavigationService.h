// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

namespace EChatMessageType
{
	enum Type : uint16;
}

class FFriendsNavigationService
	: public TSharedFromThis<FFriendsNavigationService>
	, public IFriendsNavigationService
{
public:
	virtual ~FFriendsNavigationService() {}

	virtual void ChangeViewChannel(EChatMessageType::Type ChannelSelected) = 0;
	virtual void ChangeChatChannel(EChatMessageType::Type ChannelSelected) = 0;
	virtual void CycleChatChannel(bool bReverse) = 0;
	virtual bool IsInGame() const = 0;
	virtual void HandlePageKey(bool bPageUp) = 0;

	DECLARE_EVENT_OneParam(FFriendsNavigationService, FOnPageKeyEvent, /* page up */ bool)

	virtual FOnPageKeyEvent& OnPageKeyEvent() = 0;
};

FACTORY(TSharedRef<FFriendsNavigationService>, FFriendsNavigationService, const TSharedRef<class FFriendsService>& FriendsService, bool InGame);
