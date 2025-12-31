// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogPCH.h"
#include "McpCatalogHelper.h"
#include "McpQueryResult.h"
#include "McpProfile.h"
#include "JsonObjectConverter.h"
#include "HttpModule.h"
#include "IHttpRequest.h"
#include "IHttpResponse.h"
#include "OnlineHttpRequest.h"
#include "OnlineSubsystemMcp.h"
#include "OnlinePurchaseInterface.h"
#include "OnlineIdentityInterface.h"
#include "OnlineSubsystemNames.h"
#include "GameServiceMcp.h"

#define LOCTEXT_NAMESPACE "FMcpCatalogHelper"

static const FString IN_APP_PURCHASES_STAT(TEXT("in_app_purchases"));
static const FString DAILY_PURCHASES_STAT(TEXT("daily_purchases"));

const FString FMcpCatalogHelper::UserCancelledErrorCode = TEXT("com.epicgames.catalog_helper.user_cancelled");
const FString FMcpCatalogHelper::CatalogOutOfDateErrorCode = TEXT("errors.com.epicgames.modules.gamesubcatalog.catalog_out_of_date");
const FString FMcpCatalogHelper::UnableToParseErrorCode = TEXT("errors.com.epicgames.catalog_helper.unable_to_parse_receipts");

DEFINE_LOG_CATEGORY_STATIC(LogCatalogHelper, Log, All);

struct FMcpCatalogHelper::FPurchaseRedemptionState : public TSharedFromThis<FMcpCatalogHelper::FPurchaseRedemptionState>
{
public:
	FPurchaseRedemptionState(FMcpCatalogHelper* OwnerIn)
		: State(Initialized)
	{
		check(OwnerIn);
		OwnerWeak = OwnerIn->AsShared();
	}

	~FPurchaseRedemptionState() {}

	FMcpQueryComplete OnComplete;

	void ValidatePurchases(const TArray<EAppStore::Type>& PurchasingSystems)
	{
		check(State == Initialized);
		KeepAlive = AsShared();
		RemainingSystems = PurchasingSystems;
		RemainingReceipts.Empty();
		QueryResults.Empty();
		State = ReadingReceipts;
		QueryNextSystem();
	}

	void ValidateNewReceipts(const TArray<FCatalogReceiptInfo>& Receipts)
	{
		check(State == Initialized);
		KeepAlive = AsShared();
		RemainingReceipts = Receipts;
		QueryResults.Empty();
		State = PendingValidation;
		ValidateNextReceipt();
	}

private:
	void QueryNextSystem()
	{
		check(State == ReadingReceipts);
		TSharedPtr<FMcpCatalogHelper> Owner = OwnerWeak.Pin();
		if (Owner.IsValid())
		{
			while (RemainingSystems.Num() > 0)
			{
				EAppStore::Type AppStore = RemainingSystems.Pop();
				IOnlineSubsystem* PurchasingOss = Owner->GetPurchasingOss(AppStore);
				IOnlinePurchasePtr Purchasing = PurchasingOss != nullptr ? PurchasingOss->GetPurchaseInterface() : IOnlinePurchasePtr();
				TSharedPtr<const FUniqueNetId> NetId = Owner->GetPurchasingNetId(AppStore);
				if (Purchasing.IsValid() && NetId.IsValid())
				{
					Purchasing->QueryReceipts(*NetId, true, FOnQueryReceiptsComplete::CreateSP(this, &FPurchaseRedemptionState::OnQueryReceiptsComplete, Purchasing, NetId.ToSharedRef(), AppStore));
					return;
				}
			}
		}

		State = PendingValidation;
		ValidateNextReceipt();
	}

	void OnQueryReceiptsComplete(const FOnlineError& Result, IOnlinePurchasePtr Purchasing, TSharedRef<const FUniqueNetId> UserId, EAppStore::Type AppStore)
	{
		check(State == ReadingReceipts);
		if (Result.bSucceeded)
		{
			TArray<FPurchaseReceipt> Receipts;
			Purchasing->GetReceipts(*UserId, Receipts);
			for (const FPurchaseReceipt& Receipt : Receipts)
			{
				for (const FPurchaseReceipt::FReceiptOfferEntry& OfferEntry : Receipt.ReceiptOffers)
				{
					for (const FPurchaseReceipt::FLineItemInfo& LineItem : OfferEntry.LineItems)
					{
						if (LineItem.IsRedeemable())
						{
							FCatalogReceiptInfo CatalogReceipt;
							CatalogReceipt.AppStore = AppStore;
							CatalogReceipt.AppStoreId = LineItem.ItemName;
							CatalogReceipt.ReceiptId = LineItem.UniqueId;
							CatalogReceipt.ReceiptInfo = LineItem.ValidationInfo;
							RemainingReceipts.Add(CatalogReceipt);
						}
					}
				}
			}
		}
		else
		{
			QueryResults.Add(FMcpQueryResult(Result));
		}

		QueryNextSystem();
	}

	void ValidateNextReceipt()
	{
		check(State == PendingValidation);

		TSharedPtr<FMcpCatalogHelper> Owner = OwnerWeak.Pin();
		if (Owner.IsValid())
		{
			while (RemainingReceipts.Num() > 0)
			{
				FCatalogReceiptInfo NextReceipt = RemainingReceipts.Pop();
				if (!Owner->IsReceiptRecorded(NextReceipt.AppStore, NextReceipt.ReceiptId))
				{
					FClientUrlContext Context(FMcpQueryComplete::CreateSP(AsShared(), &FPurchaseRedemptionState::VerifyRealMoneyPurchase_Complete, NextReceipt));
					Owner->GetProfileGroup().TriggerMcpRpcCommand(TEXT("VerifyRealMoneyPurchase"), FCatalogReceiptInfo::StaticStruct(), &NextReceipt, 0, Context, &Owner->GetProfile());
					return;
				}
				else
				{
					FinalizePurchase(NextReceipt);
				}
			}
		}

		check(RemainingReceipts.Num() <= 0);
		State = Complete;

		FMcpQueryResult OverallResult;
		if (QueryResults.Num() <= 0)
		{
			UE_LOG(LogCatalogHelper, Log, TEXT("Validated no receipts"));
			OverallResult = FMcpQueryResult(true);
		}
		else
		{
			bool bAnySuccess = false;
			for (const FMcpQueryResult& Result : QueryResults)
			{
				if (Result.bSucceeded)
				{
					bAnySuccess = true;
				}
			}

			OverallResult = bAnySuccess ? FMcpQueryResult(true) : QueryResults[0];
		}
		OnComplete.ExecuteIfBound(OverallResult);

		KeepAlive.Reset();
	}

	void FinalizePurchase(const FCatalogReceiptInfo& ReceiptInfo)
	{
		TSharedPtr<FMcpCatalogHelper> Owner = OwnerWeak.Pin();
		if (Owner.IsValid())
		{
			IOnlineSubsystem* PurchasingOss = Owner->GetPurchasingOss(ReceiptInfo.AppStore);
			if (PurchasingOss)
			{
				IOnlinePurchasePtr Purchasing = PurchasingOss->GetPurchaseInterface();
				if (Purchasing.IsValid())
				{
					TSharedPtr<const FUniqueNetId> UserId = Owner->GetPurchasingNetId(ReceiptInfo.AppStore);
					if (UserId.IsValid() && UserId->IsValid())
					{
						Purchasing->FinalizePurchase(*UserId, ReceiptInfo.ReceiptId);
					}
				}
				else
				{
					UE_LOG(LogCatalogHelper, Error, TEXT("No purchasing interface for %d"), (int32)ReceiptInfo.AppStore);
				}
			}
			else
			{
				UE_LOG(LogCatalogHelper, Error, TEXT("No purchasing OSS for %d"), (int32)ReceiptInfo.AppStore);
			}
		}
	}

	void VerifyRealMoneyPurchase_Complete(const FMcpQueryResult& Result, FCatalogReceiptInfo ReceiptInfo)
	{
		if (Result.bSucceeded)
		{
			FinalizePurchase(ReceiptInfo);
		}
		else
		{
			UE_LOG(LogCatalogHelper, Error, TEXT("%s while validating %s"), Result.ToLogString(), *ReceiptInfo.AppStoreId);
		}
		QueryResults.Add(Result);
		ValidateNextReceipt();
	}

private:
	TWeakPtr<FMcpCatalogHelper> OwnerWeak;

	enum MachineState
	{
		Initialized,
		ReadingReceipts,
		PendingValidation,
		Complete
	};

	MachineState State;

	TArray<EAppStore::Type> RemainingSystems;

	TArray<FCatalogReceiptInfo> RemainingReceipts;

	TArray<FMcpQueryResult> QueryResults;

	TSharedPtr<FPurchaseRedemptionState> KeepAlive;
};

FMcpCatalogHelper::FMcpCatalogHelper(UMcpProfile* OwningProfile, const FString& CatalogRouteOverride)
	: Profile(OwningProfile)
	, LastDownloadTime(FDateTime::MinValue())
	, CacheExpirationTime(FDateTime::MinValue())
	, StorefrontRefreshTime(FDateTime::MinValue())
	, bRefreshPending(false)
	, bRefreshRestart(false)
	, bCultureChangeBound(false)
	, DailyPurchaseCacheVersion(-1)
	, LastCatalogChangeRevision(-1)
	, DailyPurchaseExpirationTime(FDateTime::MinValue())
{
	CatalogRoute = CatalogRouteOverride.IsEmpty() ? TEXT("/api/storefront/v2/catalog") : CatalogRouteOverride;

	check(OwningProfile);
	auto StatChangeCb = [this](int64 ProfileRev)
	{
		if (ProfileRev != LastCatalogChangeRevision)
		{
			LastCatalogChangeRevision = ProfileRev;
			OnCatalogChanged.Broadcast();
		}
	};
	OwningProfile->OnStatChanged(IN_APP_PURCHASES_STAT).AddLambda(StatChangeCb);
	OwningProfile->OnStatChanged(DAILY_PURCHASES_STAT).AddLambda(StatChangeCb);
}

int32 FMcpCatalogHelper::GetDailyPurchaseHrs() const
{
	if (CatalogDownload.IsValid())
	{
		return CatalogDownload->DailyPurchaseHrs;
	}
	UE_LOG(LogCatalogHelper, Warning, TEXT("GetDailyPurchaseHrs accessed before catalog download complete. Assuming 24 (may be wrong) for legacy support."));
	return 24;
}

void FMcpCatalogHelper::FlushCache()
{
	if (bRefreshPending)
	{
		bRefreshRestart = true;
	}

	CatalogETag.Empty();
	CatalogDownload.Reset();
	LastDownloadTime = FDateTime::MinValue();
	CacheExpirationTime = FDateTime::MinValue();
	StorefrontRefreshTime = FDateTime::MinValue();
	DailyPurchaseCacheVersion = -1;
	DailyPurchaseExpirationTime = FDateTime::MinValue();
	DailyPurchaseCache.Empty();
}

bool FMcpCatalogHelper::IsOnlineEnabled() const
{
	return GetProfileGroup().GetOnlineSubMcp() != nullptr;
}

void FMcpCatalogHelper::FreshenCache(const FMcpQueryComplete& Callback)
{
	check(IsOnlineEnabled());
	if (GetProfileGroup().GetServerDateTime() >= CacheExpirationTime)
	{
		Refresh(Callback);
	}
	else
	{
		FOnlineSubsystemMcp* OssMcp = GetProfileGroup().GetOnlineSubMcp();
		check(OssMcp);
		OssMcp->ExecuteNextTick([Callback]()
		{
			Callback.ExecuteIfBound(FMcpQueryResult(true));
		});
	}
}

void FMcpCatalogHelper::OnRealMoneyPurchaseComplete(const FOnlineError& PurchaseResult, const TSharedRef<FPurchaseReceipt>& Receipt, EAppStore::Type AppStore, FMcpQueryComplete OnComplete)
{
	if (!PurchaseResult.bSucceeded)
	{
		UE_LOG(LogCatalogHelper, Log, TEXT("Failed purchase from appStore=%s: %s"), *EAppStore::ToString(AppStore), *PurchaseResult.ErrorRaw);

		FMcpQueryResult Result = PurchaseResult;
		if (Result.ErrorCode == TEXT("Escape") || Result.ErrorCode == TEXT("UserCanceled") || Result.ErrorCode == TEXT("UserCancelled"))
		{
			Result.ErrorCode = UserCancelledErrorCode;
		}
		OnComplete.ExecuteIfBound(Result);
		return;
	}

	TArray<FCatalogReceiptInfo> CatalogReceipts;
	for (const FPurchaseReceipt::FReceiptOfferEntry& OfferEntry : Receipt->ReceiptOffers)
	{
		for (const FPurchaseReceipt::FLineItemInfo& LineItem : OfferEntry.LineItems)
		{
			if (!LineItem.IsRedeemable())
			{
				continue;
			}

			FCatalogReceiptInfo ReceiptInfo;
			ReceiptInfo.AppStore = AppStore;
			ReceiptInfo.AppStoreId = LineItem.ItemName;
			ReceiptInfo.ReceiptId = LineItem.UniqueId;
			ReceiptInfo.ReceiptInfo = LineItem.ValidationInfo;
			CatalogReceipts.Add(ReceiptInfo);
		}
	}

	TSharedRef<FPurchaseRedemptionState> PendingPurchaseRedemption = MakeShareable(new FPurchaseRedemptionState(this));
	PendingPurchaseRedemption->OnComplete = OnComplete;
	PendingPurchaseRedemption->ValidateNewReceipts(CatalogReceipts);
}

EAppStore::Type FMcpCatalogHelper::GetActiveAppStoreId() const
{
	if (PLATFORM_PS4)
	{
		return EAppStore::PlayStationStore;
	}
	else if (PLATFORM_IOS)
	{
		return EAppStore::IOSAppStore;
	}
	else if (PLATFORM_XBOXONE)
	{
		return EAppStore::XboxLiveStore;
	}
	else
	{
		return EAppStore::EpicPurchasingService;
	}
}

TSharedPtr<const FUniqueNetId> FMcpCatalogHelper::GetPurchasingNetId(EAppStore::Type AppStoreId) const
{
	IOnlineSubsystem* OssMcp = GetProfileGroup().GetOnlineSubMcp();
	IOnlineSubsystem* PlatformOss = GetPurchasingOss(AppStoreId);
	if (OssMcp != nullptr && PlatformOss != nullptr)
	{
		if (AppStoreId == EAppStore::IOSAppStore)
		{
			return MakeShareable(new FUniqueNetIdString(TEXT("IOSTEST")));
		}

		TSharedPtr<const FUniqueNetId> McpNetId = GetProfileGroup().GetGameAccountId().GetUniqueNetId();
		if (McpNetId.IsValid())
		{
			if (OssMcp == PlatformOss)
			{
				return McpNetId;
			}

			IOnlineIdentityPtr PlatformIdentity = PlatformOss->GetIdentityInterface();
			IOnlineIdentityPtr McpIdentity = OssMcp->GetIdentityInterface();
			if (PlatformIdentity.IsValid() && McpIdentity.IsValid())
			{
				for (int32 i = 0; i < MAX_LOCAL_PLAYERS; ++i)
				{
					TSharedPtr<const FUniqueNetId> UserNetId = McpIdentity->GetUniquePlayerId(i);
					if (UserNetId.IsValid() && *McpNetId == *UserNetId)
					{
						return PlatformIdentity->GetUniquePlayerId(i);
					}
				}
			}
		}
	}
	return TSharedPtr<const FUniqueNetId>();
}

IOnlineSubsystem* FMcpCatalogHelper::GetPurchasingOss(EAppStore::Type AppStoreId) const
{
	switch (AppStoreId)
	{
	case EAppStore::PlayStationStore:
		return IOnlineSubsystem::Get(PS4_SUBSYSTEM);
	case EAppStore::IOSAppStore:
		return IOnlineSubsystem::Get(IOS_SUBSYSTEM);
	case EAppStore::XboxLiveStore:
		return IOnlineSubsystem::Get(LIVE_SUBSYSTEM);
	case EAppStore::EpicPurchasingService:
		return GetProfileGroup().GetOnlineSubMcp();
	}
	return nullptr;
}

void FMcpCatalogHelper::PurchaseCatalogEntry(const FString& GameNamespace, const TSharedRef<FStorefrontOffer>& Offer, int32 Quantity, int32 ExpectedPrice, const FMcpQueryComplete& OnComplete)
{
	if (Offer->Price.CurrencyType == EStoreCurrencyType::RealMoney)
	{
		FText ErrorMessage;

		EAppStore::Type AppStoreId = GetActiveAppStoreId();
		IOnlineSubsystem* PurchasingOss = GetPurchasingOss(AppStoreId);
		if (PurchasingOss != nullptr)
		{
			IOnlinePurchasePtr OnlinePurchase = PurchasingOss->GetPurchaseInterface();
			TSharedPtr<const FUniqueNetId> PurchasingNetId = GetPurchasingNetId(AppStoreId);
			if (OnlinePurchase.IsValid() && PurchasingNetId.IsValid() && PurchasingNetId->IsValid())
			{
				FString AppStoreOfferId = Offer->CatalogOffer.GetAppStoreId(AppStoreId);
				UE_LOG(LogCatalogHelper, Log, TEXT("Initiating purchase of offer=%s from appStore=%s"), *AppStoreOfferId, *EAppStore::ToString(AppStoreId));

				FPurchaseCheckoutRequest CheckoutRequest;
				CheckoutRequest.AddPurchaseOffer(GameNamespace, AppStoreOfferId, Quantity);
				OnlinePurchase->Checkout(*PurchasingNetId, CheckoutRequest, FOnPurchaseCheckoutComplete::CreateSP(this, &FMcpCatalogHelper::OnRealMoneyPurchaseComplete, AppStoreId, OnComplete));
				return;
			}
			else
			{
				ErrorMessage = LOCTEXT("NoOssPurchasing", "Unable to get OnlinePurchase interface from the current platform OSS");
			}
		}
		else
		{
			ErrorMessage = LOCTEXT("OssPurchasingNotConfigured", "No Purchasing OSS defined for this platform.");
		}

		UE_LOG(LogCatalogHelper, Warning, TEXT("RealMoney purchase failed: %s"), *ErrorMessage.ToString());
		FOnlineSubsystemMcp* OssMcp = GetProfileGroup().GetOnlineSubMcp();
		check(OssMcp);
		OssMcp->ExecuteNextTick([OnComplete, ErrorMessage]()
		{
			FMcpQueryResult Result;
			Result.SetFromErrorMessage(ErrorMessage);
			OnComplete.ExecuteIfBound(Result);
		});
	}
	else
	{
		FCatalogPurchaseInfo PurchaseInfo;
		PurchaseInfo.OfferId = Offer->CatalogOffer.OfferId;
		PurchaseInfo.Currency = Offer->Price.CurrencyType;
		PurchaseInfo.CurrencySubType = Offer->Price.CurrencySubType;
		PurchaseInfo.ExpectedPrice = ExpectedPrice;
		PurchaseInfo.PurchaseQuantity = Quantity;
		FClientUrlContext Context(FMcpQueryComplete::CreateSP(this, &FMcpCatalogHelper::OnVirtualCurrencyPurchaseComplete, OnComplete));
		GetProfileGroup().TriggerMcpRpcCommand(TEXT("PurchaseCatalogEntry"), FCatalogPurchaseInfo::StaticStruct(), &PurchaseInfo, 0, Context, &GetProfile());
	}
}

void FMcpCatalogHelper::OnVirtualCurrencyPurchaseComplete(const FMcpQueryResult& Response, FMcpQueryComplete Callback)
{
	UMcpProfileGroup& ProfileGroup = GetProfileGroup();
	UE_LOG(LogCatalogHelper, Display, TEXT("OnPurchaseComplete for %s [%s] bSuccess: %d Response: %s"),
	       *ProfileGroup.GetPlayerName(),
	       *ProfileGroup.GetGameAccountId().ToString(),
	       Response.bSucceeded,
	       *Response.ErrorMessage.ToString());
	if (!Response.bSucceeded && Response.ErrorCode == CatalogOutOfDateErrorCode)
	{
		Refresh(FMcpQueryComplete::CreateSP(AsShared(), &FMcpCatalogHelper::OnCatalogRefreshDone, Callback));
	}
	else
	{
		Callback.ExecuteIfBound(Response);
	}
}

void FMcpCatalogHelper::OnCatalogRefreshDone(const FMcpQueryResult& Result, FMcpQueryComplete Callback)
{
	if (!Result.bSucceeded)
	{
		UE_LOG(LogCatalogHelper, Error, TEXT("Unable to update the catalog: %d %s - %s"), Result.HttpResult, *Result.ErrorCode, *Result.ErrorMessage.ToString());
		Callback.ExecuteIfBound(Result);
	}
	else
	{
		FMcpQueryResult PurchaseResult(false);
		PurchaseResult.ErrorCode = CatalogOutOfDateErrorCode;
		Callback.ExecuteIfBound(PurchaseResult);
	}
}

void FMcpCatalogHelper::RedeemPurchases(const FMcpQueryComplete& OnComplete)
{
	TArray<EAppStore::Type> AppStores;
	AppStores.Add(EAppStore::EpicPurchasingService);
	AppStores.AddUnique(GetActiveAppStoreId());

	TSharedRef<FPurchaseRedemptionState> PendingPurchaseRedemption = MakeShareable(new FPurchaseRedemptionState(this));
	PendingPurchaseRedemption->OnComplete = OnComplete;
	PendingPurchaseRedemption->ValidatePurchases(AppStores);
}

FTimespan FMcpCatalogHelper::GetTimeUntilDailyLimitReset() const
{
	FDateTime Now = GetProfileGroup().GetServerDateTime();
	if (Now >= DailyPurchaseExpirationTime)
	{
		return FTimespan::Zero();
	}
	return DailyPurchaseExpirationTime - Now;
}

FTimespan FMcpCatalogHelper::GetTimeUntilCatalogExpiration() const
{
	FDateTime Now = GetProfileGroup().GetServerDateTime();
	if (Now >= CacheExpirationTime)
	{
		return FTimespan::Zero();
	}
	return CacheExpirationTime - Now;
}

bool FMcpCatalogHelper::GetStorefrontRefreshInterval(FDateTime& Start, FDateTime& End) const
{
	if (CatalogDownload.IsValid())
	{
		Start = LastStorefrontRefreshTime;
		End = StorefrontRefreshTime;
		return true;
	}
	return false;
}

FTimespan FMcpCatalogHelper::GetTimeUntilMarketplaceRefresh() const
{
	FDateTime Now = GetProfileGroup().GetServerDateTime();
	if (Now >= StorefrontRefreshTime)
	{
		return FTimespan::Zero();
	}
	return StorefrontRefreshTime - Now;
}

FTimespan FMcpCatalogHelper::GetCatalogCacheAge() const
{
	return GetProfileGroup().GetServerDateTime() - LastDownloadTime;
}

UMcpProfileGroup& FMcpCatalogHelper::GetProfileGroup() const
{
	return GetProfile().GetProfileGroup();
}

void FMcpCatalogHelper::Refresh(const FMcpQueryComplete& Callback)
{
	if (Callback.IsBound())
	{
		OnRefreshCompleted.Add(Callback);
	}

	if (!bRefreshPending)
	{
		bRefreshPending = true;
		check(!bRefreshRestart);

		TSharedRef<FOnlineHttpRequest> PendingHttpRequest = GetProfile().GetOnlineSubMcp()->GetMcpGameService()->CreateOnlineHttpRequest();
		PendingHttpRequest->SetVerb(TEXT("GET"));

		if (!CatalogETag.IsEmpty())
		{
			PendingHttpRequest->SetHeader(TEXT("If-None-Match"), CatalogETag);
		}

		FCultureRef CurrentCulture = FInternationalization::Get().GetCurrentCulture();
		TArray<FString> CultureChain = CurrentCulture->GetPrioritizedParentCultureNames();
		FString LanguageHeader = FString::Join(CultureChain, TEXT(" "));
		PendingHttpRequest->SetHeader(TEXT("X-EpicGames-Language"), LanguageHeader);

		FString FinalUrl = GetProfileGroup().FormatUrl(CatalogRoute, GetProfileGroup().GetGameAccountId().ToString(), GetProfile().GetProfileId());
		PendingHttpRequest->SetURL(FinalUrl);

		PendingHttpRequest->OnProcessRequestComplete().BindSP(this, &FMcpCatalogHelper::RefreshCatalog_HttpRequestComplete);
		GetProfileGroup().QueueRequest(PendingHttpRequest, FBaseUrlContext::CXC_Client, &GetProfile());
	}
}

void FMcpCatalogHelper::RefreshCatalog_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	check(bRefreshPending);

	if (bRefreshRestart)
	{
		bRefreshRestart = false;
		bRefreshPending = false;
		Refresh(FMcpQueryComplete());
		return;
	}

	FMcpQueryResult QueryResult;
	TSharedPtr<FJsonValue> JsonPayload = QueryResult.Parse(HttpResponse);
	if (QueryResult.bSucceeded)
	{
		TSharedPtr<FCatalogDownload> JsonStoreCatalog = MakeShareable(new FCatalogDownload());
		if (JsonPayload.IsValid() && JsonPayload->Type == EJson::Object &&
			FJsonObjectConverter::JsonObjectToUStruct(JsonPayload->AsObject().ToSharedRef(), JsonStoreCatalog.Get(), 0, 0))
		{
			CatalogDownload = JsonStoreCatalog;
			CatalogETag = HttpResponse->GetHeader("ETag");

			DailyPurchaseCacheVersion = -1;

			UpdateRealMoneyOffers();

			if (!bCultureChangeBound)
			{
				FInternationalization::Get().OnCultureChanged().AddSP(this, &FMcpCatalogHelper::FlushCache);
				bCultureChangeBound = true;
			}
		}
		else
		{
			QueryResult.SetFromErrorCode(TEXT("UnableToParseJson"));
			QueryResult.bSucceeded = false;
		}
	}
	else
	{
		if (QueryResult.HttpResult == EHttpResponseCodes::NotModified)
		{
			QueryResult.bSucceeded = true;
		}
	}

	if (QueryResult.bSucceeded && !CatalogDownload.IsValid())
	{
		QueryResult.SetFromErrorCode(TEXT("NoCatalogCached"));
		QueryResult.bSucceeded = false;
	}

	TArray<FUniqueOfferId> OfferIds;
	if (QueryResult.bSucceeded)
	{
		LastDownloadTime = GetProfileGroup().GetServerDateTime();
		GetProfileGroup().GetRefreshInterval(LastStorefrontRefreshTime, StorefrontRefreshTime, LastDownloadTime, CatalogDownload->RefreshIntervalHrs);

		EAppStore::Type AppStoreId = GetActiveAppStoreId();
		int32 NumOffers = 0;
		for (const FStorefront& Storefront : CatalogDownload->Storefronts)
		{
			for (const FCatalogOffer& Offer : Storefront.CatalogEntries)
			{
				++NumOffers;

				FUniqueOfferId OfferId = Offer.GetAppStoreId(AppStoreId);
				if (!OfferId.IsEmpty())
				{
					OfferIds.AddUnique(OfferId);
				}
			}
		}

		if (OfferIds.Num() > 0)
		{
			IOnlineSubsystem* PurchasingOss = GetPurchasingOss(AppStoreId);
			IOnlineStoreV2Ptr OnlineStore = PurchasingOss ? PurchasingOss->GetStoreV2Interface() : nullptr;
			TSharedPtr<const FUniqueNetId> PurchasingNetId = GetPurchasingNetId(AppStoreId);
			if (OnlineStore.IsValid() && PurchasingNetId.IsValid() && PurchasingNetId->IsValid())
			{
				OnlineStore->QueryOffersById(*PurchasingNetId, OfferIds, FOnQueryOnlineStoreOffersComplete::CreateSP(this, &FMcpCatalogHelper::RefreshCatalog_PriceCheckComplete, QueryResult));
			}
			else
			{
				UE_LOG(LogCatalogHelper, Error,
				       TEXT("Unable to QueryOffersById OnlineStore.IsVaid()=%s PurchasingNetId=%s"),
				       OnlineStore.IsValid() ? TEXT("true") : TEXT("false"),
				       PurchasingNetId.IsValid() ? *PurchasingNetId->ToString() : TEXT("invalid")
				);
				RefreshCatalog_Complete(QueryResult);
			}
		}
		else
		{
			UE_LOG(LogCatalogHelper, Log, TEXT("No RealMoney offers found (%d total offers)"), NumOffers);
			RefreshCatalog_Complete(QueryResult);
		}
	}
	else
	{
		RefreshCatalog_Complete(QueryResult);
	}
}

void FMcpCatalogHelper::RefreshCatalog_PriceCheckComplete(bool bWasSuccessful, const TArray<FUniqueOfferId>& OfferIds, const FString& ErrorStr, FMcpQueryResult InitialQueryResult)
{
	check(bRefreshPending);

	if (bRefreshRestart)
	{
		bRefreshRestart = false;
		bRefreshPending = false;
		Refresh(FMcpQueryComplete());
		return;
	}

	if (!bWasSuccessful)
	{
		UE_LOG(LogCatalogHelper, Error, TEXT("Unable to complete price check: %s"), *ErrorStr);
	}

	UpdateRealMoneyOffers();
	RefreshCatalog_Complete(InitialQueryResult);
}

void FMcpCatalogHelper::UpdateRealMoneyOffers()
{
	EAppStore::Type AppStoreId = GetActiveAppStoreId();
	IOnlineSubsystem* PurchasingOss = GetPurchasingOss(AppStoreId);
	IOnlineStoreV2Ptr OnlineStore = PurchasingOss ? PurchasingOss->GetStoreV2Interface() : nullptr;

	const FDateTime CurrentTime = GetProfileGroup().GetServerDateTime();
	CacheExpirationTime = CatalogDownload->Expiration;

	for (FStorefront& Storefront : CatalogDownload->Storefronts)
	{
		for (FCatalogOffer& Offer : Storefront.CatalogEntries)
		{
			Offer.Prices = Offer.Prices.FilterByPredicate([](const FCatalogItemPrice& Price) { return Price.CurrencyType != EStoreCurrencyType::RealMoney; });

			FString OfferId = Offer.GetAppStoreId(AppStoreId);
			if (!OfferId.IsEmpty())
			{
				TSharedPtr<FOnlineStoreOffer> StoreOfferInfo = OnlineStore.IsValid() ? OnlineStore->GetOffer(OfferId) : nullptr;
				if (StoreOfferInfo.IsValid())
				{
					if (StoreOfferInfo->ReleaseDate < CacheExpirationTime && CurrentTime < StoreOfferInfo->ReleaseDate)
					{
						CacheExpirationTime = StoreOfferInfo->ReleaseDate;
					}
					else if (StoreOfferInfo->ExpirationDate < CacheExpirationTime)
					{
						CacheExpirationTime = StoreOfferInfo->ExpirationDate;
					}

					const bool bIsOfferCurrentlyValid = (StoreOfferInfo->ReleaseDate <= CurrentTime && CurrentTime <= StoreOfferInfo->ExpirationDate && StoreOfferInfo->IsPurchaseable());
					if (bIsOfferCurrentlyValid)
					{
						FCatalogItemPrice NewPrice(StoreOfferInfo->RegularPrice, EStoreCurrencyType::RealMoney, StoreOfferInfo->CurrencyCode);
						if (!StoreOfferInfo->PriceText.IsEmpty())
						{
							NewPrice.PriceTextOverride = StoreOfferInfo->PriceText;
						}

						NewPrice.FinalPrice = StoreOfferInfo->NumericPrice;
						NewPrice.SaleExpiration = StoreOfferInfo->ExpirationDate;

						switch (StoreOfferInfo->DiscountType)
						{
						case EOnlineStoreOfferDiscountType::Percentage:
							NewPrice.SaleType = ECatalogSaleType::PercentOff;
							break;
						case EOnlineStoreOfferDiscountType::DiscountAmount:
							NewPrice.SaleType = ECatalogSaleType::AmountOff;
							break;
						case EOnlineStoreOfferDiscountType::PayAmount:
							NewPrice.SaleType = ECatalogSaleType::Strikethrough;
							break;
						case EOnlineStoreOfferDiscountType::NotOnSale:
							NewPrice.SaleType = ECatalogSaleType::NotOnSale;
							break;
						default:
							ensureMsgf(false, TEXT("Unknown DiscountType encountered"));
						}

						Offer.Prices.Add(MoveTemp(NewPrice));

						if (!StoreOfferInfo->Title.IsEmpty())
						{
							Offer.Title = StoreOfferInfo->Title;
						}

						if (!StoreOfferInfo->LongDescription.IsEmpty())
						{
							Offer.Description = StoreOfferInfo->LongDescription;
						}

						if (!StoreOfferInfo->Description.IsEmpty())
						{
							Offer.ShortDescription = StoreOfferInfo->Description;
						}
					}
				}
			}
		}
	}
}

void FMcpCatalogHelper::RefreshCatalog_Complete(const FMcpQueryResult& QueryResult)
{
	check(bRefreshPending);
	bRefreshPending = false;

	if (!QueryResult.bSucceeded)
	{
		UE_LOG(LogCatalogHelper, Warning, TEXT("Unable to refresh catalog: %s (HTTP %d)"), *QueryResult.ErrorMessage.ToString(), QueryResult.HttpResult);
	}

	if (QueryResult.bSucceeded && QueryResult.HttpResult != EHttpResponseCodes::NotModified)
	{
		OnCatalogChanged.Broadcast();
	}

	if (OnRefreshCompleted.Num() > 0)
	{
		TArray<FMcpQueryComplete> Callbacks = OnRefreshCompleted;
		OnRefreshCompleted.Empty();
		for (const FMcpQueryComplete& Cb : Callbacks)
		{
			Cb.ExecuteIfBound(QueryResult);
		}
	}
}

TArray<FString> FMcpCatalogHelper::DebugGetStorefrontNames() const
{
	TArray<FString> StorefrontNames;
	if (CatalogDownload.IsValid())
	{
		for (const FStorefront& Storefront : CatalogDownload->Storefronts)
		{
			StorefrontNames.Add(Storefront.Name);
		}
	}
	return StorefrontNames;
}

const FStorefront* FMcpCatalogHelper::GetStorefront(const FString& StorefrontName) const
{
	if (CatalogDownload.IsValid())
	{
		for (const FStorefront& Storefront : CatalogDownload->Storefronts)
		{
			if (Storefront.Name == StorefrontName)
			{
				return &Storefront;
			}
		}
	}
	return nullptr;
}

TArray<TSharedRef<FStorefrontOffer>> FMcpCatalogHelper::FindStorefrontOffersById(const FString& OfferId) const
{
	FOfferSearchFlags Flags;
	Flags.bShowIneligible = true;
	Flags.bApplyBaseFilter = false;
	return FindMatchingOffers([&OfferId](const FString& StorefrontName, const FCatalogOffer& Offer, const FCatalogItemPrice& Price)
	{
		return Offer.OfferId == OfferId;
	}, Flags);
}

TSharedPtr<FStorefrontOffer> FMcpCatalogHelper::FindOfferById(const FString& OfferId) const
{
	FOfferSearchFlags Flags;
	Flags.bSplitByPrice = false;
	Flags.bShowIneligible = true;
	Flags.bApplyPriorityFilter = false;
	TArray<TSharedRef<FStorefrontOffer>> Offers = FindMatchingOffers([&OfferId](const FString& StorefrontName, const FCatalogOffer& Offer, const FCatalogItemPrice& Price)
	{
		return Offer.OfferId == OfferId;
	}, Flags);
	if (Offers.Num() <= 0)
	{
		return TSharedPtr<FStorefrontOffer>();
	}
	return Offers[0];
}

void FMcpCatalogHelper::SetBaseFilter(TFunction<FOfferFilterType> BaseFilterIn)
{
	check(!BaseFilter);
	BaseFilter = BaseFilterIn;
}

TArray<TSharedRef<FStorefrontOffer>> FMcpCatalogHelper::FindMatchingOffers(TFunctionRef<FOfferFilterType> Predicate, const FOfferSearchFlags& Flags) const
{
	TArray<TSharedRef<FStorefrontOffer>> Result;
	if (CatalogDownload.IsValid())
	{
		bool bRunBaseFilter = Flags.bApplyBaseFilter && BaseFilter;
		for (const FStorefront& Storefront : CatalogDownload->Storefronts)
		{
			for (const FCatalogOffer& Entry : Storefront.CatalogEntries)
			{
				if (Flags.bSplitByPrice)
				{
					for (const FCatalogItemPrice& Price : Entry.Prices)
					{
						if (!bRunBaseFilter || BaseFilter(Storefront.Name, Entry, Price))
						{
							if (Predicate(Storefront.Name, Entry, Price))
							{
								TSharedRef<FStorefrontOffer> Offer = MakeShareable(new FStorefrontOffer(CatalogDownload, Entry, Price));
								Offer->QuantityRemaining = GetAmountLeftInStock(Entry);
								Result.Add(Offer);
							}
						}
					}
				}
				else if (Entry.Prices.Num() > 0)
				{
					const FCatalogItemPrice& Price = Entry.Prices[0];

					if (!bRunBaseFilter || BaseFilter(Storefront.Name, Entry, Price))
					{
						if (Predicate(Storefront.Name, Entry, Price))
						{
							TSharedRef<FStorefrontOffer> Offer = MakeShareable(new FStorefrontOffer(CatalogDownload, Entry, Price));
							Offer->QuantityRemaining = GetAmountLeftInStock(Entry);
							Result.Add(Offer);
						}
					}
				}
			}
		}
	}

	Result = Result.FilterByPredicate([&](const TSharedRef<FStorefrontOffer>& Offer)
	{
		for (const FString& FulfillmentId : Offer->CatalogOffer.DenyFulfillmentIds)
		{
			if (HasPurchasedItem(FulfillmentId))
			{
				Offer->bIsEligibleToPurchase = false;
				return Flags.bShowIneligible;
			}
		}

		for (const FString& FulfillmentId : Offer->CatalogOffer.RequiredFulfillmentIds)
		{
			if (!HasPurchasedItem(FulfillmentId))
			{
				Offer->bIsEligibleToPurchase = false;
				return Flags.bShowIneligible;
			}
		}

		Offer->bIsEligibleToPurchase = true;
		return true;
	});

	if (Flags.bApplyPriorityFilter)
	{
		Result = FilterByPriority(Result);
	}

	Result.StableSort([](const TSharedRef<FStorefrontOffer>& A, const TSharedRef<FStorefrontOffer>& B)
	{
		int32 PriorityA = A->CatalogOffer.SortPriority;
		int32 PriorityB = B->CatalogOffer.SortPriority;
		if (PriorityA == PriorityB)
		{
			return A->CatalogOffer.Title.ToString() < B->CatalogOffer.Title.ToString();
		}
		return PriorityA > PriorityB;
	});
	return Result;
}

TArray<TSharedRef<FStorefrontOffer>> FMcpCatalogHelper::GetStorefrontOffers(const FString& StorefrontName, const FOfferSearchFlags& Flags) const
{
	return FindMatchingOffers([&StorefrontName](const FString& Storefront, const FCatalogOffer& Offer, const FCatalogItemPrice& Price)
	{
		return StorefrontName == Storefront;
	}, Flags);
}

TArray<TSharedRef<FStorefrontOffer>> FMcpCatalogHelper::FilterByPriority(const TArray<TSharedRef<FStorefrontOffer>>& InOffers) const
{
	TArray<TSharedRef<FStorefrontOffer>> OutOffers;

	TMap<FString, TSharedPtr<FStorefrontOffer>> MaxPriority;
	for (const TSharedRef<FStorefrontOffer>& Entry : InOffers)
	{
		if (!Entry->CatalogOffer.CatalogGroup.IsEmpty())
		{
			TSharedPtr<FStorefrontOffer>& BestOffer = MaxPriority.FindOrAdd(Entry->CatalogOffer.CatalogGroup);
			if (BestOffer.IsValid())
			{
				if (Entry->QuantityRemaining != 0)
				{
					if (BestOffer->QuantityRemaining == 0 || Entry->CatalogOffer.CatalogGroupPriority >= BestOffer->CatalogOffer.CatalogGroupPriority)
					{
						BestOffer = Entry;
					}
				}
				else
				{
					if (BestOffer->QuantityRemaining == 0 && Entry->CatalogOffer.CatalogGroupPriority >= BestOffer->CatalogOffer.CatalogGroupPriority)
					{
						BestOffer = Entry;
					}
				}
			}
			else
			{
				BestOffer = Entry;
			}
		}
	}

	for (const TSharedRef<FStorefrontOffer>& Entry : InOffers)
	{
		if (Entry->CatalogOffer.CatalogGroup.IsEmpty())
		{
			OutOffers.Add(Entry);
		}
		else
		{
			TSharedPtr<FStorefrontOffer> BestOffer = MaxPriority.FindOrAdd(Entry->CatalogOffer.CatalogGroup);
			if (ensure(BestOffer.IsValid()) && BestOffer->CatalogOffer.OfferId == Entry->CatalogOffer.OfferId)
			{
				OutOffers.Add(Entry);
			}
		}
	}

	return OutOffers;
}

FDateTime FMcpCatalogHelper::GetDailyLimitRefreshTime() const
{
	FDateTime Start, End;
	GetProfileGroup().GetRefreshInterval(Start, End, GetProfileGroup().GetServerDateTime(), GetDailyPurchaseHrs());
	return End;
}

int32 FMcpCatalogHelper::GetAmountLeftInStock(const FCatalogOffer& CatalogOffer) const
{
	if (CatalogOffer.DailyLimit < 0)
	{
		return -1;
	}

	const TMap<FString, int32>& Purchases = GetDailyPurchases();
	const int32* PurchaseEntry = Purchases.Find(CatalogOffer.OfferId);
	int32 NumPurchased = PurchaseEntry ? *PurchaseEntry : 0;

	return FMath::Max(0, CatalogOffer.DailyLimit - NumPurchased);
}

const TMap<FString, int32>& FMcpCatalogHelper::GetDailyPurchases() const
{
	int64 ProfileRev = GetProfile().GetProfileRevision();
	FDateTime Now = GetProfileGroup().GetServerDateTime();
	if (ProfileRev != DailyPurchaseCacheVersion || Now > DailyPurchaseExpirationTime)
	{
		DailyPurchaseCacheVersion = ProfileRev;
		DailyPurchaseCache.Empty();

		TSharedPtr<const FJsonValue> Attribute = GetProfile().GetStat(DAILY_PURCHASES_STAT);
		if (Attribute.IsValid() && Attribute->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& Obj = Attribute->AsObject();
			FString LastIntervalStr;
			FDateTime LastInterval = FDateTime::MinValue();;

			int32 DailyPurchaseHrs = GetDailyPurchaseHrs();
			if (Obj->TryGetStringField(TEXT("lastInterval"), LastIntervalStr) &&
				FDateTime::ParseIso8601(*LastIntervalStr, LastInterval) &&
				GetProfileGroup().IsCurrentInterval(LastInterval, DailyPurchaseHrs, &DailyPurchaseExpirationTime))
			{
				const TSharedPtr<FJsonObject>& PurchaseMapJson = Obj->GetObjectField(TEXT("purchaseList"));
				for (const auto& It : PurchaseMapJson->Values)
				{
					if (It.Value.IsValid() && It.Value->Type == EJson::Number)
					{
						int32 Count = FMath::TruncToInt(It.Value->AsNumber());
						DailyPurchaseCache.Add(It.Key, Count);
					}
				}
			}
			else
			{
				FDateTime StartTime;
				GetProfileGroup().GetRefreshInterval(StartTime, DailyPurchaseExpirationTime, Now, DailyPurchaseHrs);
			}
		}
	}
	return DailyPurchaseCache;
}

bool FMcpCatalogHelper::IsReceiptRecorded(EAppStore::Type AppStore, const FString& ReceiptId) const
{
	TSharedPtr<const FJsonValue> IapStat = GetProfile().GetStat(IN_APP_PURCHASES_STAT);
	if (!IapStat.IsValid() || IapStat->Type != EJson::Object)
	{
		return false;
	}

	FString CheckString = FString::Printf(TEXT("%s:%s"), EAppStore::ToReceiptPrefix(AppStore), *ReceiptId);

	const TArray<TSharedPtr<FJsonValue>>* Receipts = nullptr;
	if (IapStat->AsObject()->TryGetArrayField(TEXT("receipts"), Receipts) && Receipts != nullptr)
	{
		for (const TSharedPtr<FJsonValue>& Receipt : *Receipts)
		{
			if (Receipt.IsValid() && Receipt->Type == EJson::String)
			{
				if (Receipt->AsString().Equals(CheckString))
				{
					return true;
				}
			}
		}
	}

	return false;
}

bool FMcpCatalogHelper::HasPurchasedItem(const FString& FulfillmentId) const
{
	TSharedPtr<const FJsonValue> IapStat = GetProfile().GetStat(IN_APP_PURCHASES_STAT);
	if (IapStat.IsValid() && IapStat->Type == EJson::Object)
	{
		const TArray<TSharedPtr<FJsonValue>>* Packages = nullptr;
		if (IapStat->AsObject()->TryGetArrayField(TEXT("fulfillments"), Packages) && Packages != nullptr)
		{
			for (const TSharedPtr<FJsonValue>& Package : *Packages)
			{
				if (Package.IsValid() && Package->Type == EJson::String)
				{
					if (Package->AsString().Equals(FulfillmentId))
					{
						return true;
					}
				}
			}
		}
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
