// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpCardPackItem.h"
#include "UtMcpCardPackDefinition.h"

UUtMcpCardPackDefinition::UUtMcpCardPackDefinition(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ItemType = EUtItemType::CardPack;
	CardPackType = EUtCardPackType::CardPack;

	bAutoOpen = false;

	bAllowMultipleStacks = false;
	MaxStackSize = -1;
}

UClass* UUtMcpCardPackDefinition::GetItemInstanceClass() const
{
	return UUtMcpCardPackItem::StaticClass();
}

void UUtMcpCardPackDefinition::LoadDisplayActor(TFunction<void(UClass*)>&& Callback, FDelegateHandle& Result) const
{
}

bool UUtMcpCardPackDefinition::GetExplicitCards(TArray<UObject*>& Cards) const
{
	for (TAssetPtr<UUtMcpDefinition> ItemDef : ExplicitItems)
	{
		if (UObject* Card = Cast<UObject>(ItemDef.Get()))
		{
			Cards.Add(Card);
		}
	}

	return Cards.Num() > 0;
}

bool UUtMcpCardPackDefinition::WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	if (Super::WriteJsonTemplateAttributes(Writer) == false)
	{
		return false;
	}

	bool bSuccess = true;

	Writer->WriteValue(TEXT("static_loot_tier_group"), LootTierGroup);
	Writer->WriteValue(TEXT("static_loot_tier"), LootTier);

	Writer->WriteValue(TEXT("static_direct_grant_enabled"), true);
	Writer->WriteValue(TEXT("static_auto_open"), bAutoOpen);
	Writer->WriteValue(TEXT("static_optionalSubcategory"), OptionalSubcategory);

	FString RequiredTokenName;
	if (RequiredTokenToOpen.IsValid())
	{
		RequiredTokenName = RequiredTokenToOpen->GetPersistentName();
	}
	Writer->WriteValue(TEXT("static_required_token_to_open"), RequiredTokenName);

	Writer->WriteArrayStart(TEXT("static_explicit_items"));
	for (int32 i = 0; i < ExplicitItems.Num(); ++i)
	{
		if (ExplicitItems[i].IsValid())
		{
			Writer->WriteValue(ExplicitItems[i]->GetPersistentName());
		}
		else
		{
			UE_LOG(LogUTProfile, Error, TEXT("%s cardpack contains invalid explicit items"), *GetName());
			bSuccess = false;
		}
	}
	Writer->WriteArrayEnd();

	return bSuccess;
}
