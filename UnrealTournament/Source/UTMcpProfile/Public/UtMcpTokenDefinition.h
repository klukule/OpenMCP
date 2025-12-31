// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpDefinition.h"
#include "Engine/Texture2D.h"
#include "UtMcpTokenDefinition.generated.h"

USTRUCT()
struct UTMCPPROFILE_API FCompositeSubtitution
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere)
	TArray<TAssetPtr<UUtMcpDefinition>> Substitutions;

	FCompositeSubtitution() {}
};

UCLASS(BlueprintType)
class UTMCPPROFILE_API UUtMcpTokenDefinition : public UUtMcpDefinition
{
	GENERATED_UCLASS_BODY()
public:
	virtual class UClass* GetItemInstanceClass() const override;

	virtual FString GetPersistentName() const override;

	virtual bool IsExportAllowed() const;

	inline bool IsRewardToken() const { return bIsReward; }

	inline TAssetPtr<UUtMcpDefinition> GetEquivalencyType() const
	{
		return EquivalencyType;
	}

	inline int32 GetEquivalencyQuantity() const
	{
		return EquivalencyQuantity;
	}

	UPROPERTY(EditAnywhere, Category = LootCrateDisplay)
	FText LootCrateDisplayName;

	UPROPERTY(EditAnywhere, Category = LootCrateDisplay)
	TAssetPtr<UTexture2D> LootCrateDisplayAsset;

	virtual void LoadDependenciesForExport() override
	{
		for (int32 i = 0; i < Substitutions.Num(); i++)
		{
			if (!Substitutions[i].IsNull())
			{
				Substitutions[i].LoadSynchronous();
			}
		}

		for (int32 i = 0; i < CompositeSubstitutions.Num(); i++)
		{
			for (int j = 0; j < CompositeSubstitutions[i].Substitutions.Num(); j++)
			{
				if (!CompositeSubstitutions[i].Substitutions[j].IsNull())
				{
					CompositeSubstitutions[i].Substitutions[j].LoadSynchronous();
				}
			}
		}

		if (!EquivalencyType.IsNull())
		{
			EquivalencyType.LoadSynchronous();
		}
	}

protected:
	virtual bool WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const override;

	UPROPERTY(EditAnywhere)
	bool bIsReward;

	UPROPERTY(EditAnywhere)
	TArray<TAssetPtr<UUtMcpDefinition>> Substitutions;

	UPROPERTY(EditAnywhere)
	TArray<FCompositeSubtitution> CompositeSubstitutions;

	UPROPERTY(EditAnywhere)
	TAssetPtr<UUtMcpDefinition> EquivalencyType;
	UPROPERTY(EditAnywhere)
	int32 EquivalencyQuantity;

	UPROPERTY(EditAnywhere)
	FString PersistentNameOverride;

	UPROPERTY(EditAnywhere)
	bool bMakeNewItemNotification;
};
