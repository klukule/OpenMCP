// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

DECLARE_DELEGATE_OneParam(FOnMessageProcessedEvent, bool /*Process success*/);

class FMessageSanitizerService
	: public TSharedFromThis<FMessageSanitizerService>
{
public:
	virtual ~FMessageSanitizerService() {};

	virtual void InitializeBlackList(TArray<FString>& WordList) = 0;

	virtual void InitializeWhiteList(TArray<FString>& WordList) = 0;

	virtual void SetWholeWordProfanityOnly(bool bWholeWordOnly) = 0;

	virtual void SetChatProfanityCheckInterval(float InTime) = 0;

	virtual void SetProfanityCharacter(TCHAR& InCharacter) = 0;

	virtual void AddMessage(TSharedRef<FFriendChatMessage> Message) = 0;

	DECLARE_EVENT_OneParam(FMessageSanitizerService, FMessageSanitizedEvent, TSharedRef< FFriendChatMessage > /*Sanitized Message*/)

	virtual FMessageSanitizedEvent& OnMessageSanitized() = 0;
};

FACTORY(TSharedRef< FMessageSanitizerService >, FMessageSanitizerService);
