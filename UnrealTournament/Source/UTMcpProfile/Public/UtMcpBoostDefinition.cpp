// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpBoostItem.h"
#include "UtMcpBoostDefinition.h"

UUtMcpBoostDefinition::UUtMcpBoostDefinition(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ItemType = EUtItemType::Boost;
	bAllowMultipleStacks = false;
	MaxStackSize = -1;

	BoostType = EUtBoostType::XP;
	DurationInHours = 24;
}

UClass* UUtMcpBoostDefinition::GetItemInstanceClass() const
{
	return UUtMcpBoostItem::StaticClass();
}

bool UUtMcpBoostDefinition::WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	if (Super::WriteJsonTemplateAttributes(Writer) == false)
	{
		return false;
	}

	Writer->WriteValue(TEXT("static_type"), UEnum::GetValueAsString(TEXT("UTMcpProfile.EUtBoostType"), BoostType));
	Writer->WriteValue(TEXT("static_duration"), DurationInHours);
	Writer->WriteValue(TEXT("static_direct_grant_enabled"), true);

	return true;
}
