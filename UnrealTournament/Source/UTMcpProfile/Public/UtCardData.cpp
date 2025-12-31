// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"

#include "UtCardData.h"

UUtCardData::UUtCardData(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	MaxStackSize = -1;
	bAllowMultipleStacks = true;
	ItemType = EUtItemType::Card;
}
