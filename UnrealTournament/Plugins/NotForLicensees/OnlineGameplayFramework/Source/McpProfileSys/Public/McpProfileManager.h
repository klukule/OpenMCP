// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpProfileManager.generated.h"

class UMcpProfileGroup;

USTRUCT()
struct FProfileGroupEntry
{
	GENERATED_USTRUCT_BODY()

public:
	FUniqueNetIdWrapper AccountId;
	UPROPERTY()
	UMcpProfileGroup* ProfileGroup;
};

UCLASS()
class MCPPROFILESYS_API UMcpProfileManager : public UObject
{
	GENERATED_UCLASS_BODY()
public:
	UMcpProfileGroup* GetProfileGroup(const FUniqueNetIdWrapper& AccountId, bool bAsServer) const;
	virtual UMcpProfileGroup* CreateProfileGroup(const FUniqueNetIdWrapper& AccountId, const TSharedPtr<const FUniqueNetId>& LocalPlayerAccountId, bool bAsServer, bool bReplaceExisting);
	virtual void DestroyProfileGroup(UMcpProfileGroup* ProfileGroup);

private:
	UPROPERTY()
	TArray<FProfileGroupEntry> ServerProfileGroups;

	UPROPERTY()
	TArray<FProfileGroupEntry> ClientProfileGroups;
};
