// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpItem.h"

UUtMcpItem::UUtMcpItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

int32 UUtMcpItem::GetCount() const
{
	return Count;
}

int32 UUtMcpItem::GetLevel() const
{
	return Level;
}

int32 UUtMcpItem::GetStackSpace() const
{
	if (ItemDefinition)
	{
		if (ItemDefinition->GetMaxStackSize() == -1)
		{
			return MAX_int32 / 2;
		}
		else
		{
			return FMath::Max(0, Count - ItemDefinition->GetMaxStackSize());
		}
	}

	return 0;
}

void UUtMcpItem::ParseAttributes(int64 ProfileRevision)
{
}
