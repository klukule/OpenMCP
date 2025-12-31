// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "McpProfileSysPCH.h"
#include "Online.h"
#include "McpProfileManager.h"
#include "McpProfileGroup.h"

UMcpProfileManager::UMcpProfileManager(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

UMcpProfileGroup* UMcpProfileManager::CreateProfileGroup(const FUniqueNetIdWrapper& AccountId, const TSharedPtr<const FUniqueNetId>& LocalPlayerAccountId, bool bAsServer, bool bReplaceExisting)
{
	UMcpProfileGroup* ExistingGroup = GetProfileGroup(AccountId, bAsServer);
	if (ExistingGroup != nullptr)
	{
		if (!bReplaceExisting)
		{
			return ExistingGroup;
		}

		DestroyProfileGroup(ExistingGroup);
	}

	UObject* OuterObj = GetOuter();

	FProfileGroupEntry Entry;
	Entry.AccountId = AccountId;
	Entry.ProfileGroup = NewObject<UMcpProfileGroup>(OuterObj);

#if WITH_ENGINE
	FOnlineSubsystemMcp* OnlineSubMcp = (FOnlineSubsystemMcp*)Online::GetSubsystem(OuterObj ? OuterObj->GetWorld() : nullptr, MCP_SUBSYSTEM);
#else
	FOnlineSubsystemMcp* OnlineSubMcp = (FOnlineSubsystemMcp*)IOnlineSubsystem::Get(MCP_SUBSYSTEM);
#endif

	Entry.ProfileGroup->Initialize(OnlineSubMcp, bAsServer, AccountId, LocalPlayerAccountId);

	TArray<FProfileGroupEntry>& ProfileGroupList = Entry.ProfileGroup->IsActingAsServer() ? ServerProfileGroups : ClientProfileGroups;
	ProfileGroupList.Add(Entry);
	return Entry.ProfileGroup;
}

UMcpProfileGroup* UMcpProfileManager::GetProfileGroup(const FUniqueNetIdWrapper& AccountId, bool bAsServer) const
{
	const TArray<FProfileGroupEntry>& ProfileGroupList = bAsServer ? ServerProfileGroups : ClientProfileGroups;
	for (const FProfileGroupEntry& Entry : ProfileGroupList)
	{
		if (Entry.AccountId == AccountId)
		{
			return Entry.ProfileGroup;
		}
	}
	return nullptr;
}

void UMcpProfileManager::DestroyProfileGroup(UMcpProfileGroup* ProfileGroup)
{
	if (ProfileGroup)
	{
		TArray<FProfileGroupEntry>& ProfileGroupList = ProfileGroup->IsActingAsServer() ? ServerProfileGroups : ClientProfileGroups;

		for (int32 i = 0; i < ProfileGroupList.Num(); ++i)
		{
			if (ProfileGroupList[i].ProfileGroup == ProfileGroup)
			{
				ProfileGroupList.RemoveAtSwap(i);
				return;
			}
		}
	}
}
