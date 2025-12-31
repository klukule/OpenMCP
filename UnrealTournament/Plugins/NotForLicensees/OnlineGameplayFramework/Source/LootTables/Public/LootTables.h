// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Engine/DataTable.h"
#include "Engine/DataAsset.h"
#include "ExcelImportUtil.h"
#include "LootTables.generated.h"

USTRUCT()
struct LOOTTABLES_API FLootTierDataRow : public FTableRowBase
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY(EditAnywhere, Category=LootTier)
	FString TierGroup;

	UPROPERTY(EditAnywhere, Category=LootTier)
	float Weight;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 LootTier;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 MinWorldLevel;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 MaxWorldLevel;

	UPROPERTY(EditAnywhere, Category = LootTier)
	FString StreakBreakerCurrency;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 StreakBreakerPointsMin;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 StreakBreakerPointsMax;

	UPROPERTY(EditAnywhere, Category=LootTier)
	int32 StreakBreakerPointsSpend;

	UPROPERTY(EditAnywhere, Category=LootTier)
	FString LootPackage;

	UPROPERTY(EditAnywhere, Category=LootTier)
	float NumLootPackageDrops;

	UPROPERTY(EditAnywhere, Category=LootTier)
	FString LootPackageCategoryWeight;

	UPROPERTY(EditAnywhere, Category=LootTier)
	FString LootPackageCategoryMin;

	UPROPERTY(EditAnywhere, Category=LootTier)
	FString LootPackageCategoryMax;

	UPROPERTY(EditAnywhere, Category = LootTier)
	FString Annotation;

	UPROPERTY(EditAnywhere, Category = LootTier)
	bool bPreventDuplicateRowSelection;

	FLootTierDataRow()
		: TierGroup()
		, Weight(1.f)
		, LootTier(0)
		, MinWorldLevel(-1)
		, MaxWorldLevel(-1)
		, StreakBreakerCurrency()
		, StreakBreakerPointsMin(0)
		, StreakBreakerPointsMax(0)
		, StreakBreakerPointsSpend(0)
		, LootPackage()
		, NumLootPackageDrops(0.f)
		, LootPackageCategoryWeight()
		, LootPackageCategoryMin()
		, LootPackageCategoryMax()
		, Annotation()
		, bPreventDuplicateRowSelection(false) {}
};

USTRUCT()
struct LOOTTABLES_API FLootPackageRow : public FTableRowBase
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString LootPackageID;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	float Weight;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString NamedWeightMult;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	int32 MinCount;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	int32 MaxCount;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	int32 LootPackageCategory;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString LootPackageCall;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString ItemDefinition;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString ItemAttributesJson;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	int32 MinWorldLevel;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	int32 MaxWorldLevel;

	UPROPERTY(EditAnywhere, Category=LootPackage)
	FString Annotation;

	UPROPERTY(EditAnywhere, Category = LootPackage)
	bool bPreventDuplicateRowSelection;

	FLootPackageRow()
		: LootPackageID()
		, Weight(1.f)
		, MinCount(1)
		, MaxCount(1)
		, LootPackageCategory(-1)
		, LootPackageCall()
		, ItemDefinition()
		, MinWorldLevel(-1)
		, MaxWorldLevel(-1)
		, Annotation()
		, bPreventDuplicateRowSelection(false) {}
};

USTRUCT()
struct LOOTTABLES_API FLootTableSource
{
	GENERATED_USTRUCT_BODY()

public:
	FLootTableSource();

	void GetTierRows(TArray<const FLootTierDataRow*>& Rows) const;

	void GetPackageRows(TArray<const FLootPackageRow*>& Rows) const;

public:
	UPROPERTY(EditAnywhere)
	FString SourceName;

	UPROPERTY(EditAnywhere)
	FExcelImportUtil ExcelImport;

	UPROPERTY(EditAnywhere)
	const UDataTable* LootTierData;

	UPROPERTY(EditAnywhere)
	const UDataTable* LootPackages;

	UPROPERTY(VisibleAnywhere, meta = (TitleProperty="TierGroup"))
	TArray<FLootTierDataRow> LootTierRows;

	UPROPERTY(VisibleAnywhere, meta = (TitleProperty="LootPackageID"))
	TArray<FLootPackageRow> LootPackageRows;

	UPROPERTY(Transient)
	class ULootTables* Parent;
};

UCLASS()
class LOOTTABLES_API ULootTables : public UDataAsset
{
	GENERATED_BODY()

public:
	typedef TPrettyJsonPrintPolicy<TCHAR> JsonPrintPolicy;
	typedef TSharedRef<TJsonWriter<TCHAR, JsonPrintPolicy>> FJsonWriter;

	bool ExportToJson(const FJsonWriter& Json, const TCHAR* TemplateId, TSet<FString>* ValidLootTablesOut) const;

	inline bool ExportToJson(const FJsonWriter& Json, TSet<FString>* ValidLootTablesOut) const
	{
		return ExportToJson(Json, TEXT("Data.LootTables"), ValidLootTablesOut);
	}

	DECLARE_DELEGATE_RetVal_OneParam(bool, ValidateIdCallback, const FString& /* TemplateId */);

	ValidateIdCallback OnIsValidTemplateId;

	DECLARE_DELEGATE_RetVal_OneParam(bool, ConvertItemDefToIdCallback, FString& /* ItemRefInOut */);

	ConvertItemDefToIdCallback OnConvertItemDefToId;

public:
#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
	virtual void PostLoad() override;

public:
	virtual bool NeedsLoadForClient() const override { return false; }
	virtual bool NeedsLoadForEditorGame() const override { return false; }
	virtual bool NeedsLoadForServer() const override { return false; }

private:
	bool IsValidItemReference(FString& ItemRef, bool bAllowBlank) const;
	bool CheckDropList(const FString& DropListStr, const TCHAR* KeyName) const;
	void FixupSourceParentLinks();

public:
	UPROPERTY(EditAnywhere, meta = (TitleProperty="SourceName"))
	TArray<FLootTableSource> Sources;
};
