// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CatalogTypes.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "ExcelImportUtil.h"
#include "CatalogDefinition.generated.h"

class FMultiLocHelper;

UCLASS()
class GAMESUBCATALOGEDITOR_API UCatalogFulfillment : public UDataAsset
{
	GENERATED_BODY()

public:
	UCatalogFulfillment();

	UPROPERTY(VisibleAnywhere, Category = "Catalog Info", DuplicateTransient)
	FString UniqueId;

	UPROPERTY(EditAnywhere, Category = "Catalog Info")
	bool bCrossPromotionEnabled;

	UPROPERTY(EditAnywhere, Category = "Fulfillment")
	FString FulfillmentClass;

	UPROPERTY(EditAnywhere, Category = "Fulfillment", meta = (TitleProperty="Key"))
	TArray<FCatalogKeyValue> MetaInfo;

	UPROPERTY(EditAnywhere, Category = "Fulfillment", meta = (TitleProperty="TemplateId"))
	TArray<FItemQuantity> ItemGrants;

	UPROPERTY(EditAnywhere, Category = "Fulfillment")
	FString LootTableAward;

	UPROPERTY(EditAnywhere, Category = "Fulfillment")
	FString EpicOfferGrant;

	UPROPERTY(EditAnywhere, Category = "MTX")
	FString AppStoreId[EAppStore::MAX];

	virtual void PostDuplicate(bool bDuplicateForPIE) override;
};

UCLASS(Abstract)
class GAMESUBCATALOGEDITOR_API UCatalogMetaAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	virtual void GetExportStruct(const UStruct*& StructTypeOut, const void*& StructPtrOut) const
	{
		StructTypeOut = nullptr;
		StructPtrOut = nullptr;
	}
};

USTRUCT()
struct GAMESUBCATALOGEDITOR_API FCatalogOfferDefinition : public FCatalogOffer
{
	GENERATED_BODY()

public:
	FCatalogOfferDefinition()
		: bEnabledForExport(true)
		, MetaAsset(nullptr)
		, FilterWeight(1.0f)
		, SinglePurchaseOnly_DEPRECATED(false)
		, Fulfillment_DEPRECATED(nullptr)
	{
		OfferId = FGuid::NewGuid().ToString();
	}

	inline const FString& GetName() const { return !DevName.IsEmpty() ? DevName : !Title.IsEmpty() ? Title.ToString() : OfferId; }

	UPROPERTY(EditAnywhere, Category = "Meta Info")
	bool bEnabledForExport;

	UPROPERTY(EditAnywhere, Category = "Meta Info")
	FString DevName;

	UPROPERTY(EditAnywhere, Category = "Meta Info", meta = (TitleProperty="Key"))
	TArray<FCatalogKeyValue> ServerMetaInfo;

	UPROPERTY(EditAnywhere, Category = "Display", meta = (AllowedClasses = "Texture2D,MaterialInterface,DataAsset"))
	TAssetPtr<const UObject> DisplayAsset;

	UPROPERTY(EditAnywhere, Category = "Display")
	const UCatalogMetaAsset* MetaAsset;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<const UCatalogFulfillment*> Fulfillments;

	UPROPERTY(EditAnywhere, Category = "Fulfillment", meta = (TitleProperty = "TemplateId"))
	TArray<FItemQuantity> InlineFulfillment;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<const UCatalogFulfillment*> RequiredFulfillments;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	TArray<const UCatalogFulfillment*> DenyFulfillments;

	UPROPERTY(EditAnywhere, Category = "Selection")
	FString MatchFilter;

	UPROPERTY(EditAnywhere, Category = "Selection")
	float FilterWeight;

private:
	friend class UCatalogDefinition;

	UPROPERTY()
	bool SinglePurchaseOnly_DEPRECATED;

	UPROPERTY()
	const UCatalogFulfillment* Fulfillment_DEPRECATED;
};

USTRUCT()
struct GAMESUBCATALOGEDITOR_API FCatalogTableFilter
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogTableFilter()
		: PullCount(-1) {}

	UPROPERTY(EditAnywhere, Category = "Catalog")
	FString Name;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	FString Match;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	int32 PullCount;
};

USTRUCT()
struct GAMESUBCATALOGEDITOR_API FCatalogOfferSource
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogOfferSource();

	UPROPERTY(EditAnywhere)
	FString SourceName;

	UPROPERTY(EditAnywhere)
	FExcelImportUtil ExcelImport;

	UPROPERTY(EditAnywhere, Category = "Catalog", meta = (TitleProperty = "DevName"))
	TArray<FCatalogOfferDefinition> Offers;

	UPROPERTY(Transient)
	class UCatalogDefinition* Parent;
};

UCLASS()
class GAMESUBCATALOGEDITOR_API UCatalogDefinition : public UDataAsset
{
	GENERATED_UCLASS_BODY()
public:
	UPROPERTY(VisibleAnywhere, Category = "Meta", DuplicateTransient)
	FString ETag;

	void RegenerateETag();

	UPROPERTY(EditAnywhere, Category = "Catalog")
	int32 RefreshIntervalHrs;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	int32 DailyPurchaseHrs;

	UPROPERTY(EditAnywhere, meta = (TitleProperty = "SourceName"))
	TArray<FCatalogOfferSource> Sources;

	UPROPERTY()
	TArray<FCatalogOfferDefinition> CatalogOffers_DEPRECATED;

	UPROPERTY(EditAnywhere, Category = "Daily Rotating Catalog", meta = (TitleProperty = "Match"))
	TArray<FCatalogTableFilter> StorefrontFilters;

#if WITH_EDITOR
	void GetDisplayAssets(TArray<FString>& Filenames) const;
protected:
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

public:
	virtual void PostLoad() override;

private:
	void FixupSourceParentLinks();
};

#if WITH_EDITOR
struct GAMESUBCATALOGEDITOR_API FCatalogExporter
{
public:
	typedef TPrettyJsonPrintPolicy<TCHAR> JsonPrintPolicy;
	typedef TJsonWriter<TCHAR, JsonPrintPolicy> JsonWriter;

	bool ExportCatalog(const TSharedRef<JsonWriter>& JsonOut, const TCHAR* TemplateId, const TSharedRef<JsonWriter>& LocJsonOut, const TCHAR* LocTemplateId, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const;

	bool ExportCatalog(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const;

	DECLARE_DELEGATE_RetVal_OneParam(bool, ValidateIdCallback, const FString&);

	ValidateIdCallback OnIsValidTemplateId;
	ValidateIdCallback OnIsValidLootTable;
	TSharedPtr<FMultiLocHelper> MultiLocHelper;

protected:
	virtual bool IsValidTemplateId(const FString& TemplateId) const { return OnIsValidTemplateId.IsBound() ? OnIsValidTemplateId.Execute(TemplateId) : false; }

	virtual bool IsValidLootTable(const FString& LootTableId) const { return OnIsValidLootTable.IsBound() ? OnIsValidLootTable.Execute(LootTableId) : false; }

	virtual bool ValidateCatalogOffer(const FCatalogOfferDefinition& CatalogOffer, const TArray<const UCatalogFulfillment*>& Fulfillments) const;

	virtual void WriteCatalogOfferToJson(const TSharedRef<JsonWriter>& JsonOut, const FCatalogOfferDefinition& CatalogOffer) const;

	virtual void WriteCatalogOfferLocalizationToJson(const TSharedRef<JsonWriter>& JsonOut, const FString& CultureCode, const FCatalogOfferDefinition& CatalogOffer) const;

	virtual void WriteCatalogToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const;
	virtual void WriteCatalogLocToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const;

	virtual void WriteFulfillmentToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogFulfillment& Fulfillment, const FString& DevName) const;

	virtual void WriteStorefrontFilters(const TSharedRef<JsonWriter>& JsonOut, const TArray<FCatalogTableFilter>& StoreFrontFilters) const;

protected:
	void WriteCommonOfferFields(const TSharedRef<JsonWriter>& JsonOut, const FCatalogOfferDefinition& CatalogOffer) const;
};
#endif
