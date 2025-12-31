// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpBoostItem.h"
#include "UtMcpBoostDefinition.h"
#include "AssetData.h"


UUtMcpBoostItem::UUtMcpBoostItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

UUtMcpBoostDefinition* UUtMcpBoostItem::GetInternalData() const
{
	return const_cast<UUtMcpBoostDefinition*>(Cast<const UUtMcpBoostDefinition>(GetItemDefinition()));
}

void UUtMcpBoostItem::ParseAttributes(int64 ProfileRevision)
{
	Super::ParseAttributes(ProfileRevision);

	if (Cast<const UUtMcpBoostDefinition>(ItemDefinition) == NULL)
	{
		UE_LOG(LogUTProfile, Warning, TEXT("Failed to find BoostItemDefinition for UUtMcpBoostItem with Template %s!"), *GetTemplateId());

		ItemDefinition = NULL;
	}
}
