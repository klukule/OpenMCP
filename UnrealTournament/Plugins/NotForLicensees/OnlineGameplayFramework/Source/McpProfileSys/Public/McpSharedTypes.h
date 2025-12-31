// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "JsonObjectWrapper.h"
#include "McpQueryResult.h"

#include "McpSharedTypes.generated.h"

USTRUCT()
struct MCPPROFILESYS_API FMcpLootEntry
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemType;

	UPROPERTY()
	FString ItemGuid;

	UPROPERTY()
	int32 Quantity;

	UPROPERTY()
	FJsonObjectWrapper Attributes;

	FMcpLootEntry()
		: Quantity(1) {}

	FMcpLootEntry(const FString& InItemType, int32 InQuantity = 1)
		: ItemType(InItemType)
		, Quantity(InQuantity) {}
};

USTRUCT()
struct MCPPROFILESYS_API FMcpLootResult
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString TierGroupName;

	UPROPERTY()
	TArray<FMcpLootEntry> Items;
};

USTRUCT()
struct MCPPROFILESYS_API FMcpItemIdAndQuantity
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemId;

	UPROPERTY()
	int32 Quantity;
};
