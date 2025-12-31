// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpTokenItem.h"

UUtMcpTokenItem::UUtMcpTokenItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

UUtMcpTokenDefinition* UUtMcpTokenItem::GetInternalData() const
{
	return const_cast<UUtMcpTokenDefinition*>(Cast<const UUtMcpTokenDefinition>(GetItemDefinition()));
}