// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpCardPackItem.h"

UUtMcpCardPackItem::UUtMcpCardPackItem(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

UUtMcpCardPackDefinition* UUtMcpCardPackItem::GetInternalData() const
{
	return const_cast<UUtMcpCardPackDefinition*>(Cast<const UUtMcpCardPackDefinition>(GetItemDefinition()));
}

void UUtMcpCardPackItem::ParseAttributes(int64 ProfileRevision)
{
	Super::ParseAttributes(ProfileRevision);

	if (Cast<const UUtMcpCardPackDefinition>(ItemDefinition) == NULL)
	{
		UE_LOG(LogUTProfile, Warning, TEXT("Failed to find CardPackDefinition for CardPack with Template %s!"), *GetTemplateId());

		ItemDefinition = NULL;
	}
}
