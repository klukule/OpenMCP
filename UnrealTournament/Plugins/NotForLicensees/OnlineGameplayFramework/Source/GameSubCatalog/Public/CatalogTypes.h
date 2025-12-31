// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpSharedTypes.h"
#include "CatalogTypes.generated.h"

UENUM()
namespace EStoreCurrencyType
{
	enum Type
	{
		RealMoney,
		MtxCurrency,
		GameItem,
		Other,

		MAX UMETA(Hidden)
	};
}

namespace EStoreCurrencyType
{
	GAMESUBCATALOG_API FString ToString(EStoreCurrencyType::Type CurrencyType);
}

UENUM()
namespace EAppStore
{
	enum Type
	{
		DebugStore = 0 UMETA(Hidden),
		EpicPurchasingService,
		IOSAppStore,
		WeChatAppStore,
		GooglePlayAppStore,
		KindleStore,
		PlayStationStore,
		XboxLiveStore,

		MAX UMETA(Hidden)
	};
}

namespace EAppStore
{
	GAMESUBCATALOG_API FString ToString(EAppStore::Type AppStore);
	GAMESUBCATALOG_API const TCHAR* ToReceiptPrefix(EAppStore::Type AppStore);
}

UENUM()
namespace ECatalogSaleType
{
	enum Type
	{
		NotOnSale = 0 UMETA(Hidden),
		UndecoratedNewPrice,
		AmountOff,
		PercentOff,
		PercentOn,
		Strikethrough,

		MAX UMETA(Hidden)
	};
}

namespace ECatalogSaleType
{
	GAMESUBCATALOG_API FString ToString(ECatalogSaleType::Type SaleType);
}

USTRUCT()
struct GAMESUBCATALOG_API FCatalogReceiptInfo
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY()
	TEnumAsByte<EAppStore::Type> AppStore;

	UPROPERTY()
	FString AppStoreId;

	UPROPERTY()
	FString ReceiptId;

	UPROPERTY()
	FString ReceiptInfo;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogPurchaseInfo
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY()
	FString OfferId;

	UPROPERTY()
	int32 PurchaseQuantity;

	UPROPERTY()
	TEnumAsByte<EStoreCurrencyType::Type> Currency;

	UPROPERTY()
	FString CurrencySubType;

	UPROPERTY()
	int32 ExpectedPrice;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogKeyValue
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogKeyValue() {}

	FCatalogKeyValue(const FString& KeyIn, const FString& ValueIn)
		: Key(KeyIn)
		, Value(ValueIn) {}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	FString Key;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	FString Value;
};

USTRUCT()
struct FCatalogItemSalePrice
{
	GENERATED_BODY()

public:
	FCatalogItemSalePrice()
		: SalePrice(-1)
		, SaleType(ECatalogSaleType::NotOnSale)
		, StartTime(FDateTime::MinValue())
		, EndTime(FDateTime::MaxValue()) {}

public:
	UPROPERTY(EditAnywhere, Category = "Sales")
	int32 SalePrice;

	UPROPERTY(EditAnywhere, Category = "Sales")
	TEnumAsByte<ECatalogSaleType::Type> SaleType;

	UPROPERTY(EditAnywhere, Category = "Sales")
	FDateTime StartTime;

	UPROPERTY(EditAnywhere, Category = "Sales")
	FDateTime EndTime;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogItemPrice
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogItemPrice()
		: CurrencyType(EStoreCurrencyType::MtxCurrency)
		, CurrencySubType()
		, RegularPrice(-1)
		, FinalPrice(-1)
		, SaleType(ECatalogSaleType::NotOnSale)
		, SaleExpiration(FDateTime::MaxValue()) {}

	FCatalogItemPrice(int32 RegularPriceIn, EStoreCurrencyType::Type CurrencyIn, const FString& SubTypeIn)
		: CurrencyType(CurrencyIn)
		, CurrencySubType(SubTypeIn)
		, RegularPrice(RegularPriceIn)
		, FinalPrice(RegularPriceIn)
		, SaleType(ECatalogSaleType::NotOnSale)
		, SaleExpiration(FDateTime::MaxValue()) {}

	UPROPERTY(EditAnywhere, Category = "Price")
	TEnumAsByte<EStoreCurrencyType::Type> CurrencyType;

	UPROPERTY(EditAnywhere, Category = "Price")
	FString CurrencySubType;

	UPROPERTY(EditAnywhere, Category = "Price")
	int32 RegularPrice;

	UPROPERTY()
	int32 FinalPrice;

	UPROPERTY()
	FText PriceTextOverride;

	UPROPERTY()
	TEnumAsByte<ECatalogSaleType::Type> SaleType;

	UPROPERTY()
	FDateTime SaleExpiration;

#if WITH_EDITORONLY_DATA
	UPROPERTY(EditAnywhere, Category = "Price")
	TArray<FCatalogItemSalePrice> SalePrices;
#endif // WITH_EDITORONLY_DATA

public:
	FText GetRegularPriceText() const;

	FText GetFinalPriceText() const;

	FText GetSaleText() const;

	int32 GetNumericPrice() const { return FinalPrice; }

	bool IsOnSale(const FDateTime& CurrentTime) const { return SaleType != ECatalogSaleType::NotOnSale && FinalPrice < RegularPrice && SaleExpiration >= CurrentTime; }
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogMetaAssetInfo
{
	GENERATED_USTRUCT_BODY()

public:
	template <typename STRUCT_T>
	FORCEINLINE bool Parse(STRUCT_T& DataOut) const
	{
		return Parse(STRUCT_T::StaticStruct(), &DataOut);
	}

	bool Parse(const UStruct* StructType, void* DataOut) const;

	UPROPERTY()
	FString StructName;

	UPROPERTY()
	FJsonObjectWrapper Payload;
};

USTRUCT()
struct GAMESUBCATALOG_API FItemQuantity
{
	GENERATED_USTRUCT_BODY()

public:
	FItemQuantity()
		: TemplateId()
		, Quantity(0) {}

	FItemQuantity(const FString& TemplateIdIn, int32 QuantityIn)
		: TemplateId(TemplateIdIn)
		, Quantity(QuantityIn) {}

	UPROPERTY(EditAnywhere, Category = "Item")
	FString TemplateId;

	UPROPERTY(EditAnywhere, Category = "Item")
	int32 Quantity;

	UPROPERTY(EditAnywhere, Category = "Attributes", meta = (TitleProperty = "JsonString"))
	FJsonObjectWrapper Attributes;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogOffer
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogOffer()
		: DailyLimit(-1)
		, WeeklyLimit(-1)
		, CatalogGroupPriority(0)
		, SortPriority(0) {}

	FString GetMetaValue(const FString& Key) const;
	int32 GetMetaAsInt(const FString& Key, int32 DefaultValue = -1) const;
	bool GetMetaAsBool(const FString& Key, bool bDefaultValue = false) const;
	const FCatalogItemPrice* GetPriceIn(EStoreCurrencyType::Type Currency, const FString& SubType = FString()) const;
	FString GetAppStoreId(EAppStore::Type Store) const;
	bool IsRealMoneyOffer() const;

	UPROPERTY(VisibleAnywhere, Category = "Meta Info")
	FString OfferId;

	UPROPERTY(EditAnywhere, Category = "Meta Info", meta = (TitleProperty = "Key"))
	TArray<FCatalogKeyValue> MetaInfo;

	UPROPERTY(EditAnywhere, Category = "Catalog", meta = (TitleProperty = "CurrencyType"))
	TArray<FCatalogItemPrice> Prices;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	int32 DailyLimit;

	UPROPERTY(EditAnywhere, Category = "Catalog")
	int32 WeeklyLimit;

	UPROPERTY(EditAnywhere, Category = "Display")
	TArray<FString> Categories;

	UPROPERTY(EditAnywhere, Category = "Display")
	FString CatalogGroup;

	UPROPERTY(EditAnywhere, Category = "Display")
	int32 CatalogGroupPriority;

	UPROPERTY(EditAnywhere, Category = "Display")
	int32 SortPriority;

	UPROPERTY(EditAnywhere, Category = "Display")
	FText Title;

	UPROPERTY(EditAnywhere, Category = "Display")
	FText ShortDescription;

	UPROPERTY(EditAnywhere, Category = "Display", meta=(MultiLine="true"))
	FText Description;

	UPROPERTY(EditAnywhere, Category = "Display")
	FString AppStoreId[EAppStore::MAX];

	UPROPERTY()
	FCatalogMetaAssetInfo MetaAssetInfo;

	UPROPERTY()
	FString DisplayAssetPath;

	UPROPERTY()
	TArray<FString> RequiredFulfillmentIds;

	UPROPERTY()
	TArray<FString> DenyFulfillmentIds;

	UPROPERTY()
	TArray<FItemQuantity> ItemGrants;
};

USTRUCT()
struct GAMESUBCATALOG_API FStorefront
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY()
	FString Name;

	UPROPERTY()
	TArray<FCatalogOffer> CatalogEntries;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogDownload
{
	GENERATED_USTRUCT_BODY()

public:
	FCatalogDownload();

	UPROPERTY()
	int32 RefreshIntervalHrs;

	UPROPERTY()
	int32 DailyPurchaseHrs;

	UPROPERTY()
	FDateTime Expiration;

	UPROPERTY()
	TArray<FStorefront> Storefronts;
};

USTRUCT()
struct GAMESUBCATALOG_API FCatalogPurchaseNotification
{
	GENERATED_USTRUCT_BODY()

public:
	static const FString TypeStr;

	UPROPERTY()
	FMcpLootResult LootResult;
};

struct FStorefrontOffer : TSharedFromThis<FStorefrontOffer>
{
public:
	FStorefrontOffer(const TSharedPtr<FCatalogDownload>& RootDownload, const FCatalogOffer& CatalogOffer, const FCatalogItemPrice& Price);

	const FCatalogOffer& CatalogOffer;
	const FCatalogItemPrice& Price;
	int QuantityRemaining;
	bool bIsEligibleToPurchase;

private:
	TSharedPtr<const FCatalogDownload> RootDownload;
};
