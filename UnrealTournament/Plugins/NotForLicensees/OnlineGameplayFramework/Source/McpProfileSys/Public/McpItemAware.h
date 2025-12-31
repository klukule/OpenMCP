// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "OnlineSubsystemMcp.h"

#include "McpItemAware.generated.h"

class FMcpItem;

UINTERFACE()
class MCPPROFILESYS_API UMcpItemAware : public UInterface
{
	GENERATED_BODY()
};

class MCPPROFILESYS_API IMcpItemAware
{
	GENERATED_BODY()

public:
	virtual bool PopulateFromMcpItem(const FMcpItem& McpItem) = 0;

	virtual void PostAdd() = 0;

	virtual void ProcessItemDestroy() = 0;

	virtual bool ProcessAttributeChange(const FString& AttrName, const TSharedPtr<FJsonValue>& AttrValue, int64 ProfileRevision) = 0;

	virtual void UpdateQuantity(int32 Quantity) = 0;

	virtual bool HasPendingPersistentChanges() const;

	virtual void MarkPersistentChangesResolved();

	virtual TSharedPtr<FMcpItem> CreateMcpItem() const;
};
