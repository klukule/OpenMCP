// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpDefinition.h"

FString EUtItemType_ToString(EUtItemType ItemType)
{
	return UUtMcpDefinition::GetEUtItemTypeEnum()->GetEnumNameStringByValue((int64)ItemType);
}

UUtMcpDefinition::UUtMcpDefinition(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	MaxStackSize = 1;
}

const TAssetPtr<UObject>& UUtMcpDefinition::GetIconAsset() const
{
	return ItemDisplayAsset;
}

UEnum* UUtMcpDefinition::GetEUtItemTypeEnum()
{
	static UEnum* EnumClass = FindObject<UEnum>(nullptr, TEXT("UTMcpProfile.EUtItemType"));
	return EnumClass;
}

FText UUtMcpDefinition::GetDisplayName(bool bBaseName) const
{
	if (bBaseName || DisplayNamePrefix.IsEmpty())
	{
		return ItemDisplayName;
	}
	else
	{
		return FText::Format(NSLOCTEXT("DisplayNameFormat", "DisplayNameFormat", "{0} {1}"), DisplayNamePrefix, ItemDisplayName);
	}
}

bool UUtMcpDefinition::DoesAllowMultipleStacks() const
{
	return bAllowMultipleStacks;
}

bool UUtMcpDefinition::WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	Writer->WriteValue(TEXT("static_max_stack_size"), GetMaxStackSize());
	Writer->WriteValue(TEXT("static_max_num_stacks"), DoesAllowMultipleStacks() ? -1 : 1);

	return true;
}

FString UUtMcpDefinition::GetPersistentName() const
{
	FString PersistentName;

	EUtItemType TemplateType = EUtItemType_GetTemplateType(ItemType);

	if (TemplateType != EUtItemType::Max_None)
	{
		PersistentName = EUtItemType_ToString(TemplateType);
		PersistentName += TEXT(".");
		PersistentName += GetName();
	}

	return PersistentName;
}

EUtItemType UUtMcpDefinition::GetItemTypeFromPersistentName(const FString& PersistentName, FString* OutItemName)
{
	FString NameToLookup = PersistentName;
	if (PersistentName.Contains(TEXT(".")))
	{
		PersistentName.Split(TEXT("."), &NameToLookup, OutItemName);
	}

	for (uint8 i = 0; i < (uint8)EUtItemType::Max_None; ++i)
	{
		const FString NameToCheck = EUtItemType_ToString((EUtItemType)i);

		if (NameToCheck == NameToLookup)
		{
			return (EUtItemType)i;
		}
	}
	return EUtItemType::Max_None;
}
