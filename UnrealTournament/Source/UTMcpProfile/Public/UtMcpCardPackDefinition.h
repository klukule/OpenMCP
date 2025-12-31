// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpDefinition.h"
#include "UtMcpTokenDefinition.h"
#include "UtMcpCardPackDefinition.generated.h"

UENUM(BlueprintType)
enum class EUtCardPackType : uint8
{
	CardPack,
	LootCrate,
	Chest,
	Other
};

UCLASS(BlueprintType, MinimalAPI)
class UUtMcpCardPackDefinition : public UUtMcpDefinition
{
	GENERATED_UCLASS_BODY()

private:
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnDisplayActorLoaded, UClass*);

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString LootTierGroup;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 LootTier;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TAssetPtr<UUtMcpTokenDefinition> RequiredTokenToOpen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUtCardPackType CardPackType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	bool bAutoOpen;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FString OptionalSubcategory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<TAssetPtr<UUtMcpDefinition>> ExplicitItems;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = Display)
	TAssetSubclassOf<class AActor> DisplayActor;

	virtual class UClass* GetItemInstanceClass() const override;

	void LoadDisplayActor(TFunction<void(UClass*)>&& Callback, FDelegateHandle& Result) const;

	UFUNCTION(BlueprintCallable, BlueprintPure = false, Category = CardPack)
	bool GetExplicitCards(TArray<class UObject*>& Cards) const;

	virtual void LoadDependenciesForExport() override
	{
		if (!RequiredTokenToOpen.IsNull())
		{
			RequiredTokenToOpen.LoadSynchronous();
		}
	}

protected:
	virtual bool WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const override;

	mutable FOnDisplayActorLoaded OnDisplayActorLoaded;
};
