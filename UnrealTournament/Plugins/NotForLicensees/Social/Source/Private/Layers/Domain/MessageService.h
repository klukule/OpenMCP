// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "IChatCommunicationService.h"
#include "FriendsMessageType.h"

struct FFriendChatMessage
{
	FFriendChatMessage()
		: bViewed(false)
		, bIsExpired(false)
		, bIsStale(false)
		, bRequiresSanitation(false)
		, bCustomDecoratorsAllowed(false) {};

	EChatMessageType::Type MessageType;
	FText FromName;
	FText ToName;
	FText Message;
	FDateTime MessageTime;
	FDateTime ExpireTime;
	TSharedPtr<class FChatMessage> MessageRef;
	TSharedPtr<const FUniqueNetId> SenderId;
	TSharedPtr<const FUniqueNetId> RecipientId;
	bool bIsFromSelf;
	bool bViewed;
	bool bIsExpired;
	bool bIsStale;
	bool bRequiresSanitation;
	FString CharacterName;
	bool bCustomDecoratorsAllowed;
};

class FMessageService
	: public TSharedFromThis<FMessageService>
	, public IChatCommunicationService
{
public:
	virtual ~FMessageService() {};

	virtual void Login() = 0;
	virtual void Logout() = 0;

	virtual const TArray<TSharedRef<FFriendChatMessage>>& GetMessages() const = 0;

	virtual void JoinPublicRoom(const FString& RoomName) = 0;


	virtual bool GetGlobalChatRoomId(FString& OutGlobalRoomId) const = 0;

	virtual void AddPublicRoom(const FString& RoomName) = 0;

	virtual bool OpenGlobalChat() = 0;

	virtual bool IsInGlobalChat() const = 0;

	virtual EOnlinePresenceState::Type GetOnlineStatus() = 0;

	virtual bool IsThrottled() = 0;

	virtual void RegisterGameMessageSent() = 0;

	virtual void RemovePartyMessages() = 0;

	virtual void RemoveTeamMessages() = 0;

	virtual TSharedPtr<class FFriendsAndChatAnalytics> GetAnalytics() const = 0;

	DECLARE_EVENT_OneParam(FMessageService, FOnChatPublicRoomJoinedEvent, const FString& /*RoomName*/)
	virtual FOnChatPublicRoomJoinedEvent& OnChatPublicRoomJoined() = 0;

	DECLARE_EVENT_OneParam(FMessageService, FOnChatPublicRoomExitedEvent, const FString& /*RoomName*/)
	virtual FOnChatPublicRoomExitedEvent& OnChatPublicRoomExited() = 0;
};

FACTORY(TSharedRef< FMessageService >, FMessageService,
        const TSharedRef<class FOSSScheduler>& OSSScheduler,
        const TSharedRef<class FFriendsService>& FriendsService,
        const TSharedRef<class FGameAndPartyService>& GamePartyService,
        const TSharedRef<class FChatNotificationService>& NotificationService,
        const TSharedRef<class FMessageSanitizerService>& MessageSanitzingService,
        const TSharedRef<class FChatSettingsService>& ChatSettingService);
