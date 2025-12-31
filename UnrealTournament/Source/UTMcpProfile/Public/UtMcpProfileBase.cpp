// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpProfileManager.h"
#include "UtMcpProfileBase.h"
#include "AssetRegistryModule.h"
#include "ARFilter.h"

UUtMcpProfileBase::UUtMcpProfileBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

void UUtMcpProfileBase::Initialize(UMcpProfileGroup* InProfileGroup, const FString& InProfileId)
{
	Super::Initialize(InProfileGroup, InProfileId);

	ClassMap.Add(TEXT("Item"), LoadClass<UObject>(NULL, TEXT("/Script/UnrealTournament.UTProfileItem")));

	for (EUtMcpProfile::Type McpProfile : TEnumRange<EUtMcpProfile::Type>())
	{
		if (InProfileId.StartsWith(EUtMcpProfile::ToString(McpProfile), ESearchCase::IgnoreCase))
		{
			ProfileType = McpProfile;
			break;
		}
	}
	checkSlow(ProfileType != EUtMcpProfile::None);
}

bool UUtMcpProfileBase::IsSharedProfile() const
{
	return GetProfileManager().IsSharedAccount();
}

UObject* UUtMcpProfileBase::GetItemTemplateObject(UClass* TemplateClass, const FString& TemplateID) const
{
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FString> RootPaths;
	FPackageName::QueryRootContentPaths(RootPaths);

#if WITH_EDITOR
	RootPaths.Remove(TEXT("/Engine/"));
	RootPaths.Remove(TEXT("/Game/"));
	RootPaths.Remove(TEXT("/Paper2D/"));
	RootPaths.Add(TEXT("/Game/RestrictedAssets/ProfileItems/"));
	AssetRegistry.ScanPathsSynchronous(RootPaths);
#endif

	FARFilter ARFilter;
	if (TemplateClass != NULL)
	{
		ARFilter.ClassNames.Add(TemplateClass->GetFName());
		TArray<FName> OldNames = FLinkerLoad::FindPreviousNamesForClass(TemplateClass->GetPathName(), false);
		ARFilter.ClassNames.Append(OldNames);
	}
	ARFilter.bRecursivePaths = true;
	ARFilter.bIncludeOnlyOnDiskAssets = true;
	ARFilter.bRecursiveClasses = true;

	TArray<FAssetData> AssetList;
	AssetRegistry.GetAssets(ARFilter, AssetList);

	FString ObjectNameStr;
	TemplateID.Split(TEXT("."), NULL, &ObjectNameStr);
	FName ObjectName(*ObjectNameStr);
	for (const FAssetData& Data : AssetList)
	{
		if (Data.AssetName == ObjectName)
		{
			UObject* Result = Data.GetAsset();
			if (Result != NULL)
			{
				return Result;
			}
		}
	}
	return NULL;
}

void UUtMcpProfileBase::ItemPostLoad(FMcpItem* Item)
{
	UClass* InstanceClass = ClassMap.FindRef(Item->ItemType);
	if (InstanceClass != NULL)
	{
		Item->Instance = GetItemTemplateObject(InstanceClass, Item->TemplateId);
	}
}

UObject* UUtMcpProfileBase::CreateItemInstance(UClass* InstanceClass, FString InstanceId)
{
	return NULL;
}

void UUtMcpProfileBase::GetItemsByTemplateType(TArray<UObject*>& Result, const FString& TemplateType) const
{
	TArray<TSharedRef<const FMcpItem>> McpItems;
	GetItemsByTemplateType(McpItems, TemplateType);
	for (const TSharedRef<const FMcpItem>& Item : McpItems)
	{
		if (Item->Instance != NULL)
		{
			Result.Add(Item->Instance);
		}
	}
}

void UUtMcpProfileBase::GetItemsByTemplateType(TArray<TSharedRef<const FMcpItem>>& Result, const FString& TemplateType) const
{
	const TSet<FString>* Items = GetItemsByType(TemplateType);
	if (Items != NULL)
	{
		for (const FString& InstanceId : *Items)
		{
			TSharedPtr<const FMcpItem> Item = GetItem(InstanceId);
			if (Item.IsValid())
			{
				Result.Add(Item.ToSharedRef());
			}
		}
	}
}
