// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IFriendsNavigationService
{
public:
	virtual ~IFriendsNavigationService() {}

	virtual void SetOutgoingChatFriend(TSharedRef<class IFriendItem> FriendItem, bool SetChannel = true, bool bSetFocus = false) = 0;

	virtual void SetOutgoingChatFriend(const FUniqueNetId& InUserID, bool bSetFocus = false) = 0;

	DECLARE_EVENT_OneParam(IFriendsNavigationService, FViewChangedEvent, EChatMessageType::Type /* Channel Selected */);

	virtual FViewChangedEvent& OnChatViewChanged() = 0;

	DECLARE_EVENT_OneParam(IFriendsNavigationService, FChannelChangedEvent, EChatMessageType::Type /* Channel Selected */);

	virtual FChannelChangedEvent& OnChatChannelChanged() = 0;

	DECLARE_EVENT_TwoParams(IFriendsNavigationService, FFriendSelectedEvent, TSharedRef<class IFriendItem> /*FriendItem*/, bool /*bSetFocus*/);

	virtual FFriendSelectedEvent& OnChatFriendSelected() = 0;

	DECLARE_EVENT_OneParam(IFriendsNavigationService, FCycleChatTabEvent, bool /*bReverse*/)

	virtual FCycleChatTabEvent& OnCycleChatTabEvent() = 0;
};
