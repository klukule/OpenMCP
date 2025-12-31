// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "FriendsMessageType.h"

class IChatCommunicationService
{
public:
	virtual void AddProfanityBlackList(TArray<FString>& WordList, const FString& Culture) = 0;
	virtual void AddProfanityWhiteList(TArray<FString>& WordList, const FString& Culture) = 0;
	virtual void AddProfanityList(const FString& WordList, const FString& Culture, bool bIsWhiteList) = 0;
	virtual void SetWholeWordProfanityOnly(bool bWholeWordOnly) = 0;
	virtual bool IsCultureAdded(const FString& CultureName, bool bIsWhiteList) = 0;
	virtual bool SendRoomMessage(const FString& RoomName, const FString& MsgBody) = 0;
	virtual bool SendPrivateMessage(TSharedPtr<IFriendItem> Friend, const FString& MsgBody) = 0;
	virtual void SendGameMessage(const FString& MsgBody) = 0;
	virtual void SendTeamMessage(const FString& MsgBody) = 0;
	virtual void SendPartyMessage(const FString& MsgBody) = 0;
	virtual void EnableChatThrottle(int32 TicketCount, float TicketInterval) = 0;
	virtual void DisableChatThrottle() = 0;
	virtual void InsertMessage(const FText& MsgBody, EChatMessageType::Type MessageType, const TSharedPtr<const FUniqueNetId> NetID = nullptr) = 0;
	virtual void RemoveGameAdminMessages() = 0;
	virtual void SetChatProfanityCheckInterval(float InTime) = 0;
	virtual void SetChatProfanityCharacter(TCHAR InCharacter) = 0;

	DECLARE_EVENT_OneParam(IChatCommunicationService, FOnChatMessageAddedEvent, const TSharedRef<struct FFriendChatMessage> /*The chat message*/)
	virtual FOnChatMessageAddedEvent& OnChatMessageAdded() = 0;

	DECLARE_EVENT_TwoParams(IChatCommunicationService, FOnChatMessageReceivedEvent, EChatMessageType::Type /*Type of message received*/, TSharedPtr<IFriendItem> /*Friend if chat type is whisper*/);
	virtual FOnChatMessageReceivedEvent& OnChatMessageRecieved() = 0;

	DECLARE_EVENT_OneParam(IChatCommunicationService, FOnFriendsSendNetworkMessageEvent, const FString& /* the message */)
	virtual FOnFriendsSendNetworkMessageEvent& OnNetworkMessageSentEvent() = 0;
};
