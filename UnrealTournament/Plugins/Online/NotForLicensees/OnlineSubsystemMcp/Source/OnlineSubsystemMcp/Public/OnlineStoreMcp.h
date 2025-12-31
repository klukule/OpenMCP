#pragma once

#include "OnlineStoreInterfaceV2.h"

class FOnlineStoreMcp : public IOnlineStoreV2, public FBaseServiceMcp, public TSharedFromThis<FOnlineStoreMcp, ESPMode::ThreadSafe>
{
public:
	FOnlineStoreMcp(FOnlineSubsystemMcp* InSubsystem)
		: FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	virtual void QueryCategories(const FUniqueNetId& UserId, const FOnQueryOnlineStoreCategoriesComplete& Delegate = FOnQueryOnlineStoreCategoriesComplete()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::QueryCategories is not implemented"));
	}

	virtual void GetCategories(TArray<FOnlineStoreCategory>& OutCategories) const override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::GetCategories is not implemented"));
	}

	virtual void QueryOffersByFilter(const FUniqueNetId& UserId, const FOnlineStoreFilter& Filter, const FOnQueryOnlineStoreOffersComplete& Delegate = FOnQueryOnlineStoreOffersComplete()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::QueryOffersByFilter is not implemented"));
	}

	virtual void QueryOffersById(const FUniqueNetId& UserId, const TArray<FUniqueOfferId>& OfferIds, const FOnQueryOnlineStoreOffersComplete& Delegate = FOnQueryOnlineStoreOffersComplete()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::QueryOffersById is not implemented"));
	}

	virtual void GetOffers(TArray<FOnlineStoreOfferRef>& OutOffers) const override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::GetOffers is not implemented"));
	}

	virtual TSharedPtr<FOnlineStoreOffer> GetOffer(const FUniqueOfferId& OfferId) const override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStoreMcp::GetOffer is not implemented"));
		return nullptr;
	}
};
