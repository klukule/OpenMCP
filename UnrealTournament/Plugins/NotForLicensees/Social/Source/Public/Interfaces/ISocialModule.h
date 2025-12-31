// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once
#include "IFriendsAndChatManager.h"

DECLARE_DELEGATE_RetVal(bool, FFriendsSystemReady)


DECLARE_LOG_CATEGORY_EXTERN(LogSocial, Display, All);
DECLARE_LOG_CATEGORY_EXTERN(LogSocialChat, Display, All);

class ISocialModule
	: public IModuleInterface
{
public:
	static inline ISocialModule& Get()
	{
		return FModuleManager::LoadModuleChecked<ISocialModule>("Social");
	}

	virtual TSharedRef<IFriendsAndChatManager> GetFriendsAndChatManager(FName OSSInstanceName = TEXT(""), bool InGame = false) = 0;


	virtual void DestroyManagers() = 0;

public:
	virtual ~ISocialModule() {}
};
