// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogPCH.h"
#include "CatalogTypes.h"
#include "JsonObjectConverter.h"

FCatalogDownload::FCatalogDownload()
	: RefreshIntervalHrs(24)
	, DailyPurchaseHrs(24) {}

bool FCatalogMetaAssetInfo::Parse(const UStruct* StructType, void* DataOut) const
{
	check(StructType != nullptr);
	check(DataOut != nullptr);

	if (StructType->GetName() != StructName)
	{
		UE_LOG(LogGameSubCatalog, Error, TEXT("Unable to Parse FCatalogMetaAssetInfo as %s because it is serialized as %s"), *StructType->GetName(), *StructName);
		return false;
	}

	if (!Payload.JsonObject.IsValid())
	{
		UE_LOG(LogGameSubCatalog, Error, TEXT("Unable to Parse FCatalogMetaAssetInfo as %s because no Json Payload was returned by the server"), *StructName);
		return false;
	}

	if (!FJsonObjectConverter::JsonObjectToUStruct(Payload.JsonObject.ToSharedRef(), StructType, DataOut, 0, 0))
	{
		UE_LOG(LogGameSubCatalog, Error, TEXT("Unable to Parse FCatalogMetaAssetInfo as %s: see JSON errors above."), *StructName);
		return false;
	}

	return true;
}

FString FCatalogOffer::GetMetaValue(const FString& SearchKey) const
{
	for (const FCatalogKeyValue& Pair : MetaInfo)
	{
		if (Pair.Key.Equals(SearchKey, ESearchCase::IgnoreCase))
		{
			return Pair.Value;
		}
	}
	return FString();
}

int32 FCatalogOffer::GetMetaAsInt(const FString& Key, int32 DefaultValue) const
{
	FString Value = GetMetaValue(Key);
	if (Value.IsEmpty() || !FCString::IsNumeric(*Value))
	{
		return DefaultValue;
	}
	return FCString::Atoi(*Value);
}

bool FCatalogOffer::GetMetaAsBool(const FString& Key, bool bDefaultValue) const
{
	FString Value = GetMetaValue(Key);
	if (Value == "true" || Value == "1" || Value == "yes")
	{
		return true;
	}
	else if (Value == "false" || Value == "0" || Value == "no")
	{
		return false;
	}
	return bDefaultValue;
}

const FCatalogItemPrice* FCatalogOffer::GetPriceIn(EStoreCurrencyType::Type Currency, const FString& SubType) const
{
	for (const FCatalogItemPrice& Price : Prices)
	{
		if (Price.CurrencyType == Currency && (SubType.IsEmpty() || Price.CurrencySubType == SubType))
		{
			return &Price;
		}
	}
	return nullptr;
}

FString FCatalogOffer::GetAppStoreId(EAppStore::Type Store) const
{
	if (Store < 0 || Store >= EAppStore::MAX)
	{
		return FString();
	}
	return AppStoreId[Store];
}

bool FCatalogOffer::IsRealMoneyOffer() const
{
	for (const FString& Id : AppStoreId)
	{
		if (!Id.IsEmpty())
		{
			return true;
		}
	}
	return false;
}

FString EStoreCurrencyType::ToString(EStoreCurrencyType::Type CurrencyType)
{
	return UEnum::GetValueAsString(TEXT("/Script/GameSubCatalog.EStoreCurrencyType"), CurrencyType);
}

FString EAppStore::ToString(EAppStore::Type AppStore)
{
	return UEnum::GetValueAsString(TEXT("/Script/GameSubCatalog.EAppStore"), AppStore);
}

FString ECatalogSaleType::ToString(ECatalogSaleType::Type SaleType)
{
	return UEnum::GetValueAsString(TEXT("/Script/GameSubCatalog.ECatalogSaleType"), SaleType);
}

const TCHAR* EAppStore::ToReceiptPrefix(EAppStore::Type AppStore)
{
	switch (AppStore)
	{
	case DebugStore:
		return TEXT("DEBUG");
	case EpicPurchasingService:
		return TEXT("EPIC");
	case IOSAppStore:
		return TEXT("APPLE");
	case WeChatAppStore:
		return TEXT("WECHAT");
	case GooglePlayAppStore:
		return TEXT("GOOGLE_PLAY");
	case KindleStore:
		return TEXT("KINDLE");
	case PlayStationStore:
		return TEXT("SONY");
	case XboxLiveStore:
		return TEXT("XBOX_LIVE");
	default:
		ensure(false);
		return TEXT("UNKNOWN");
	}
}

FStorefrontOffer::FStorefrontOffer(const TSharedPtr<FCatalogDownload>& InRootDownload, const FCatalogOffer& InCatalogOffer, const FCatalogItemPrice& InPrice)
	: CatalogOffer(InCatalogOffer)
	, Price(InPrice)
	, QuantityRemaining(-1)
	, bIsEligibleToPurchase(true)
	, RootDownload(InRootDownload) {}

const FString FCatalogPurchaseNotification::TypeStr(TEXT("CatalogPurchase"));

FText FCatalogItemPrice::GetRegularPriceText() const
{
	if (CurrencyType == EStoreCurrencyType::RealMoney)
	{
		return FText::AsCurrencyBase(RegularPrice, CurrencySubType);
	}

	return FText::AsNumber(RegularPrice);
}

FText FCatalogItemPrice::GetFinalPriceText() const
{
	if (!PriceTextOverride.IsEmpty())
	{
		return PriceTextOverride;
	}

	if (CurrencyType == EStoreCurrencyType::RealMoney)
	{
		return FText::AsCurrencyBase(GetNumericPrice(), CurrencySubType);
	}

	return FText::AsNumber(GetNumericPrice());
}

FText FCatalogItemPrice::GetSaleText() const
{
	static const FVector2D PercentOffVector = FVector2D(0.0f, 1.0f);
	static const FVector2D PercentOnVector = FVector2D(1.0f, 0.0f);

	switch (SaleType)
	{
	case ECatalogSaleType::NotOnSale:
	case ECatalogSaleType::UndecoratedNewPrice:
		return FText::GetEmpty();
	case ECatalogSaleType::PercentOff:
		{
			const float PercentValue = FMath::GetMappedRangeValueUnclamped(FVector2D(RegularPrice, 0.0f), PercentOffVector, GetNumericPrice());
			return FText::AsPercent(PercentValue);
		}
	case ECatalogSaleType::PercentOn:
		{
			const float PercentValue = FMath::GetMappedRangeValueUnclamped(FVector2D(RegularPrice, 0.0f), PercentOnVector, GetNumericPrice());
			return FText::AsPercent(PercentValue);
		}
	case ECatalogSaleType::AmountOff:
		{
			const int32 AmountOff = RegularPrice - GetNumericPrice();
			if (CurrencyType == EStoreCurrencyType::RealMoney)
			{
				return FText::AsCurrencyBase(AmountOff, CurrencySubType);
			}
			return FText::AsNumber(AmountOff);
		}
	case ECatalogSaleType::Strikethrough:
		return GetRegularPriceText();
	}

	checkf(false, TEXT("Unhandled SaleType"));
	return FText::GetEmpty();
}
