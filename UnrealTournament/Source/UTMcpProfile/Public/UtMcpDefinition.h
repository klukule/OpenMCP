// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Engine/DataAsset.h"
#include "UtMcpTypes.h"
#include "McpItemDefinitionBase.h"
#include "UtMcpDefinition.generated.h"

UCLASS(ABSTRACT, BlueprintType)
class UTMCPPROFILE_API UUtMcpDefinition : public UMcpItemDefinitionBase
{
	GENERATED_UCLASS_BODY()

public:
	virtual UClass* GetItemInstanceClass() const { return NULL; }

	virtual EUtItemType GetItemType() const
	{
		return ItemType;
	}

	virtual EUTItemRarity GetItemRarity() const
	{
		return ItemRarity;
	}

	virtual FText GetDescription() const
	{
		return ItemDisplayDescription;
	}

	virtual FString GetTemplateId() const override { return GetPersistentName(); }

	virtual bool WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const;

	static const FString TemplateType() { return TEXT("Definition"); }
	virtual FString GetTemplateType() const { return TemplateType(); };

	virtual bool DoesAllowMultipleStacks() const;

	static UEnum* GetEUtItemTypeEnum();

	virtual FText GetDisplayName() const override { return GetDisplayName(false); }
	virtual FText GetDisplayName(bool bBaseName) const;

	static EUtItemType GetItemTypeFromPersistentName(const FString& PersistentName, FString* OutItemName = NULL);

	virtual void LoadDependenciesForExport() {}

	UFUNCTION(BlueprintCallable, Category = Display)
	const TAssetPtr<UObject>& GetIconAsset() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Display, AssetRegistrySearchable)
	FText ItemDisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Display, meta = (MultiLine = "true"))
	FText ItemDisplayDescription;

	UPROPERTY()
	FText DisplayNamePrefix;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Functionality)
	uint32 bAllowMultipleStacks : 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Functionality, meta = (UIMin = "1", UIMax = "999"))
	int32 MaxStackSize;

	UPROPERTY(BlueprintReadOnly)
	EUtItemType ItemType;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Display)
	EUTItemRarity ItemRarity;

	UPROPERTY(BlueprintReadOnly)
	FString TemplateId;

	UPROPERTY(EditDefaultsOnly, Category = Display, meta = (AllowedClasses = "MaterialInterface,Texture2D"))
	TAssetPtr<UObject> ItemDisplayAsset;

	virtual FString GetPersistentName() const;

	virtual int32 GetMaxStackSize() const { return MaxStackSize; }

	virtual bool IsExportAllowed() const
	{
		return true;
	};
};
