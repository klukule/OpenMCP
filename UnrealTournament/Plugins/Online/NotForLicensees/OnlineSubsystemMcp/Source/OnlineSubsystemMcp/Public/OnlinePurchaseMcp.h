#pragma once

#include "BaseServiceMcp.h"
#include "OnlinePurchaseInterface.h"

class FOnlinePurchaseMcp : public IOnlinePurchase, public FBaseServiceMcp, public TSharedFromThis<FOnlinePurchaseMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePurchaseMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlinePurchaseMcp() override {}

	virtual bool IsAllowedToPurchase(const FUniqueNetId& UserId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::IsAllowedToPurchase is not implemented"));
		return false;
	}

	virtual void Checkout(const FUniqueNetId& UserId, const FPurchaseCheckoutRequest& CheckoutRequest, const FOnPurchaseCheckoutComplete& Delegate) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::Checkout is not implemented"));
	}

	virtual void FinalizePurchase(const FUniqueNetId& UserId, const FString& ReceiptId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::FinalizePurchase is not implemented"));
	}

	virtual void RedeemCode(const FUniqueNetId& UserId, const FRedeemCodeRequest& RedeemCodeRequest, const FOnPurchaseRedeemCodeComplete& Delegate) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::RedeemCode is not implemented"));
	}

	virtual void QueryReceipts(const FUniqueNetId& UserId, bool bRestoreReceipts, const FOnQueryReceiptsComplete& Delegate) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::QueryReceipts is not implemented"));
	}

	virtual void GetReceipts(const FUniqueNetId& UserId, TArray<FPurchaseReceipt>& OutReceipts) const override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlinePurchaseMcp::GetReceipts is not implemented"));
	}
};
