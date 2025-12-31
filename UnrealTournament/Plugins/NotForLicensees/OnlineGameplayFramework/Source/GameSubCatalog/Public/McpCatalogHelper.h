// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CatalogTypes.h"

class UMcpProfile;
class UMcpProfileGroup;
class IHttpRequest;
class FPurchaseReceipt;
class FUniqueNetId;
class IOnlineSubsystem;

struct GAMESUBCATALOG_API FMcpCatalogHelper : public TSharedFromThis<FMcpCatalogHelper>
{
public:
	FMcpCatalogHelper(UMcpProfile* OwningProfile, const FString& CatalogRouteOverride = FString());
	struct FPurchaseRedemptionState;

	static const FString UserCancelledErrorCode;
	static const FString CatalogOutOfDateErrorCode;
	static const FString UnableToParseErrorCode;

	FORCEINLINE UMcpProfile& GetProfile() const { return *Profile; }

	bool IsOnlineEnabled() const;

	UMcpProfileGroup& GetProfileGroup() const;

	void FlushCache();

	void FreshenCache(const FMcpQueryComplete& Callback = FMcpQueryComplete());

	void Refresh(const FMcpQueryComplete& Callback);

	FORCEINLINE const FDateTime& GetLastRefreshDate() const { return LastDownloadTime; }
	FORCEINLINE const FDateTime& GetCacheExpirationTime() const { return CacheExpirationTime; }
	FORCEINLINE const FDateTime& GetStorefrontRefreshTime() const { return StorefrontRefreshTime; }

	FTimespan GetCatalogCacheAge() const;

	FORCEINLINE bool IsDownloadPending() const { return bRefreshPending; }

	FSimpleMulticastDelegate OnCatalogChanged;

	FTimespan GetTimeUntilMarketplaceRefresh() const;
	FTimespan GetTimeUntilCatalogExpiration() const;
	FTimespan GetTimeUntilDailyLimitReset() const;

	void RedeemPurchases(const FMcpQueryComplete& OnComplete);

	void PurchaseCatalogEntry(const FString& GameNamespace, const TSharedRef<FStorefrontOffer>& Offer, int32 Quantity, int32 ExpectedPrice, const FMcpQueryComplete& OnComplete);

public:
	TArray<FString> DebugGetStorefrontNames() const;

	const FStorefront* GetStorefront(const FString& StorefrontName) const;

	struct FOfferSearchFlags
	{
		FOfferSearchFlags(bool bApplyPriorityFilterIn = true)
			: bSplitByPrice(true)
			, bShowIneligible(false)
			, bApplyPriorityFilter(bApplyPriorityFilterIn)
			, bApplyBaseFilter(true) {}

		bool bSplitByPrice;
		bool bShowIneligible;
		bool bApplyPriorityFilter;
		bool bApplyBaseFilter;
	};

	TArray<TSharedRef<FStorefrontOffer>> FindStorefrontOffersById(const FString& OfferId) const;

	TSharedPtr<FStorefrontOffer> FindOfferById(const FString& OfferId) const;

	typedef bool FOfferFilterType(const FString& StorefrontName, const FCatalogOffer& Offer, const FCatalogItemPrice& Price);
	TArray<TSharedRef<FStorefrontOffer>> FindMatchingOffers(TFunctionRef<FOfferFilterType> Predicate, const FOfferSearchFlags& Flags = FOfferSearchFlags()) const;

	TArray<TSharedRef<FStorefrontOffer>> GetStorefrontOffers(const FString& StorefrontName, const FOfferSearchFlags& Flags = FOfferSearchFlags(false)) const;

	TArray<TSharedRef<FStorefrontOffer>> FilterByPriority(const TArray<TSharedRef<FStorefrontOffer>>& InOffers) const;

	FDateTime GetDailyLimitRefreshTime() const;

	int32 GetAmountLeftInStock(const FCatalogOffer& CatalogOffer) const;

	bool HasPurchasedItem(const FString& FulfillmentId) const;

	bool IsReceiptRecorded(EAppStore::Type AppStore, const FString& ReceiptId) const;

	void SetBaseFilter(TFunction<FOfferFilterType> BaseFilterIn);

	bool GetStorefrontRefreshInterval(FDateTime& Start, FDateTime& End) const;

protected:
	IOnlineSubsystem* GetPurchasingOss(EAppStore::Type AppStoreId) const;

	EAppStore::Type GetActiveAppStoreId() const;

	TSharedPtr<const FUniqueNetId> GetPurchasingNetId(EAppStore::Type AppStoreId) const;

	void RefreshCatalog_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	const TMap<FString, int32>& GetDailyPurchases() const;

	void UpdateRealMoneyOffers();

	int32 GetDailyPurchaseHrs() const;

private:
	void OnRealMoneyPurchaseComplete(const FOnlineError& PurchaseResult, const TSharedRef<FPurchaseReceipt>& Receipt, EAppStore::Type AppStore, FMcpQueryComplete OnComplete);
	void OnVirtualCurrencyPurchaseComplete(const FMcpQueryResult& Response, FMcpQueryComplete Callback);
	void OnCatalogRefreshDone(const FMcpQueryResult& Result, FMcpQueryComplete Callback);
	void RefreshCatalog_PriceCheckComplete(bool bWasSuccessful, const TArray<FString>& OfferIds, const FString& Error, FMcpQueryResult InitialQueryResult);
	void RefreshCatalog_Complete(const FMcpQueryResult& QueryResult);

private:
	TWeakObjectPtr<UMcpProfile> Profile;
	FString CatalogETag;
	TSharedPtr<FCatalogDownload> CatalogDownload;
	FDateTime LastDownloadTime;
	FDateTime CacheExpirationTime;
	FDateTime StorefrontRefreshTime;
	FDateTime LastStorefrontRefreshTime;
	FString CatalogRoute;
	TArray<FMcpQueryComplete> OnRefreshCompleted;
	TFunction<FOfferFilterType> BaseFilter;
	bool bRefreshPending;
	bool bRefreshRestart;
	bool bCultureChangeBound;
	mutable int64 DailyPurchaseCacheVersion;
	mutable int64 LastCatalogChangeRevision;
	mutable FDateTime DailyPurchaseExpirationTime;
	mutable TMap<FString, int32> DailyPurchaseCache;
};
