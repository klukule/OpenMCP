// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "OnlineSubsystemNames.h"

DEFINE_LOG_CATEGORY(LogSocial);
DEFINE_LOG_CATEGORY(LogSocialChat);

class FSocialModule
	: public ISocialModule
{
public:

	virtual TSharedRef<IFriendsAndChatManager> GetFriendsAndChatManager(FName MCPInstanceName, bool InGame) override
	{
		FFriendsAndChatOptions InitOptions;
		InitOptions.Game = InGame;
		InitOptions.ExternalOnlineSub = IOnlineSubsystem::GetByPlatform();
		if (MCPInstanceName == TEXT(""))
		{
			if (!DefaultManager.IsValid())
			{
				DefaultManager = MakeShareable(new FFriendsAndChatManager());
				DefaultManager->Initialize(InitOptions);
			}
			return DefaultManager.ToSharedRef();
		}
		else
		{
			TSharedRef<FFriendsAndChatManager>* FoundManager = ManagerMap.Find(MCPInstanceName);
			if (FoundManager != nullptr)
			{
				return *FoundManager;
			}
		}

		TSharedRef<FFriendsAndChatManager> NewManager = MakeShareable(new FFriendsAndChatManager());
		NewManager->Initialize(InitOptions);
		ManagerMap.Add(MCPInstanceName, NewManager);
		return NewManager;
	}

	virtual void DestroyManagers()
	{
		if (DefaultManager.IsValid())
		{
			DefaultManager->SetAnalyticsProvider(nullptr);
			DefaultManager->Logout();
			DefaultManager.Reset();
		}

		for (auto It = ManagerMap.CreateIterator(); It; ++It)
		{
			TSharedRef<FFriendsAndChatManager> Manager = It.Value();
			Manager->SetAnalyticsProvider(nullptr);
			Manager->Logout();
		}
		ManagerMap.Reset();
	}

public:

	virtual void StartupModule() override {}

	virtual void ShutdownModule() override
	{
		if (DefaultManager.IsValid())
		{
			DefaultManager.Reset();
		}
		ManagerMap.Reset();
	}

private:
	TSharedPtr<FFriendsAndChatManager> DefaultManager;
	TMap<FName, TSharedRef<FFriendsAndChatManager>> ManagerMap;
};


IMPLEMENT_MODULE(FSocialModule, Social);
