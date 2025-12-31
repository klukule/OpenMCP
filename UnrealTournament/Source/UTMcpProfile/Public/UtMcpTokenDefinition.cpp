// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpTokenDefinition.h"
#include "UtMcpTokenItem.h"

UUtMcpTokenDefinition::UUtMcpTokenDefinition(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, bIsReward(true)
	, EquivalencyType(nullptr)
	, EquivalencyQuantity(0)
	, bMakeNewItemNotification(true)
{
	ItemType = EUtItemType::Token;
	bAllowMultipleStacks = false;
	MaxStackSize = 1;
}

UClass* UUtMcpTokenDefinition::GetItemInstanceClass() const
{
	return UUtMcpTokenItem::StaticClass();
}

FString UUtMcpTokenDefinition::GetPersistentName() const
{
	if (PersistentNameOverride.Len())
	{
		return PersistentNameOverride;
	}
	return Super::GetPersistentName();
}

bool UUtMcpTokenDefinition::IsExportAllowed() const
{
	if (PersistentNameOverride.Len())
	{
		return false;
	}
	return true;
}

bool UUtMcpTokenDefinition::WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	bool bSuccess = true;

	if (Super::WriteJsonTemplateAttributes(Writer) == false)
	{
		return false;
	}

	{
		Writer->WriteArrayStart(TEXT("static_substitutions"));

		for (int32 i = 0; i < Substitutions.Num(); ++i)
		{
			Writer->WriteArrayStart();
			if (Substitutions[i].IsValid())
			{
				Writer->WriteValue(Substitutions[i]->GetPersistentName());
			}
			else
			{
				UE_LOG(LogUTProfile, Error, TEXT("%s token contains invalid substitutions"), *GetName());
				bSuccess = false;
			}
			Writer->WriteArrayEnd();
		}

		for (int32 i = 0; i < CompositeSubstitutions.Num(); ++i)
		{
			Writer->WriteArrayStart();
			for (int32 j = 0; j < CompositeSubstitutions[i].Substitutions.Num(); ++j)
			{
				TAssetPtr<UUtMcpDefinition> CompositePart = CompositeSubstitutions[i].Substitutions[j];
				if (CompositePart.IsValid())
				{
					Writer->WriteValue(CompositePart->GetPersistentName());
				}
				else
				{
					UE_LOG(LogUTProfile, Error, TEXT("%s token contains invalid compisite substitutions"), *GetName());
					bSuccess = false;
				}
			}
			Writer->WriteArrayEnd();
		}

		Writer->WriteArrayEnd();
	}

	if (EquivalencyType.IsValid())
	{
		Writer->WriteValue(TEXT("static_equivalence_type"), EquivalencyType->GetPersistentName());
	}
	else if (EquivalencyQuantity > 0)
	{
		Writer->WriteValue(TEXT("static_equivalence_type"), TEXT(""));
		UE_LOG(LogUTProfile, Error, TEXT("%s token contains invalid equivalency"), *GetName());
		bSuccess = false;
	}
	Writer->WriteValue(TEXT("static_equivalence_quantity"), EquivalencyQuantity);
	Writer->WriteValue(TEXT("static_make_new_item_notification"), bMakeNewItemNotification);

	return bSuccess;
}
