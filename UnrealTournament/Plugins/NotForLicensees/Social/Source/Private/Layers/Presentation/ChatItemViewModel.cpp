// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatItemViewModel.h"
#include "ChatViewModel.h"

class FChatItemViewModelImpl
	: public FChatItemViewModel
{
public:
	virtual FText GetMessage() const override
	{
		return ChatMessage->Message;
	}

	virtual const EChatMessageType::Type GetMessageType() const override
	{
		return ChatMessage->MessageType;
	}

	virtual FDateTime GetMessageTime() const override
	{
		return ChatMessage->MessageTime;
	}

	virtual FText GetSenderName() const override
	{
		return ChatMessage->FromName;
	}

	virtual FText GetRecipientName() const override
	{
		return ChatMessage->ToName;
	}

	virtual FString GetCharacterName() const override
	{
		return ChatMessage->CharacterName;
	}

	virtual const TSharedPtr<const FUniqueNetId> GetSenderID() const override
	{
		return ChatMessage->SenderId;
	}

	virtual const TSharedPtr<const FUniqueNetId> GetRecipientID() const override
	{
		return ChatMessage->RecipientId;
	}

	const bool IsFromSelf() const override
	{
		return ChatMessage->bIsFromSelf;
	}

	virtual void SetViewed() override
	{
		ChatMessage->bViewed = true;
	}

	virtual void SetStale() override
	{
		ChatMessage->bIsStale = true;
	}

	virtual bool IsStale() const override
	{
		return ChatMessage->bIsStale;
	}

	virtual void SetExpired() override
	{
		ChatMessage->bIsExpired = true;
	}

	virtual bool IsExpired() const override
	{
		return ChatMessage->bIsExpired;
	}

	virtual bool IsCustomDecoratorsAllowed() const override
	{
		return ChatMessage->bCustomDecoratorsAllowed;
	}

private:
	FChatItemViewModelImpl(const TSharedRef<FFriendChatMessage>& InChatMessage)
		: ChatMessage(InChatMessage) {}

private:
	TSharedRef<FFriendChatMessage> ChatMessage;

	friend FChatItemViewModelFactory;
};

TSharedRef<FChatItemViewModel> FChatItemViewModelFactory::Create(
	const TSharedRef<FFriendChatMessage>& ChatMessage)
{
	TSharedRef<FChatItemViewModelImpl> ViewModel = MakeShareable(new FChatItemViewModelImpl(ChatMessage));
	return ViewModel;
}
