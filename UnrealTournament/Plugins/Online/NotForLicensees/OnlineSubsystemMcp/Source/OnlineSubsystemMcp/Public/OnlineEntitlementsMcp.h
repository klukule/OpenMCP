#pragma once

#include "CommerceServiceMcp.h"
#include "OnlineEntitlementsInterface.h"

/**
 * Details of an entitlement in MCP
 */
struct FOnlineEntitlementMcp : FOnlineEntitlement, FOnlineJsonSerializable
{
	/** Additional attributes associated with the entitlement */
	FJsonSerializableKeyValueMap Attributes;

	/**
	 * @return Any additional data associated with the entitlement
	 */
	virtual bool GetAttribute(const FString& AttrName, FString& OutAttrValue) const override
	{
		if (Attributes.Contains(AttrName))
		{
			OutAttrValue = Attributes[AttrName];
			return true;
		}
		return false;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		JSON_SERIALIZE("id", Id);
		JSON_SERIALIZE("entitlementName", Name);
		JSON_SERIALIZE("catalogItemId", ItemId);
		JSON_SERIALIZE("namespace", Namespace);
		JSON_SERIALIZE("consumable", bIsConsumable);
		JSON_SERIALIZE("useCount", ConsumedCount);
	END_ONLINE_JSON_SERIALIZER
};

/**
 * MCP implementation of the online entitlements interface
 */
class FOnlineEntitlementsMcp : public IOnlineEntitlements, public FCommerceServiceMcp
{
	typedef TMap<FString, TSharedRef<FOnlineEntitlementMcp>> FEntitlementMap;
	typedef TMap<FString, FEntitlementMap> FEntitlementNamespaceMap;
	typedef TMap<FUniqueNetIdString, FEntitlementNamespaceMap> FUserEntitlementMap;

public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineEntitlementsMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineEntitlementsMcp() override {}
	
	//~ Begin IOnlineEntitlements interface
	virtual TSharedPtr<FOnlineEntitlement> GetEntitlement(const FUniqueNetId& UserId, const FUniqueEntitlementId& EntitlementId) override;
	virtual TSharedPtr<FOnlineEntitlement> GetItemEntitlement(const FUniqueNetId& UserId, const FString& ItemId) override;
	virtual void GetAllEntitlements(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineEntitlement>>& OutUserEntitlements) override;
	virtual bool QueryEntitlements(const FUniqueNetId& UserId, const FString& Namespace, const FPagedQuery& Page = FPagedQuery()) override;
	//~ End IOnlineEntitlements interface

private:
	/** Appends the namespace to the URL */
	FString AppendNamespaceUrl(const FString& Url, const FString& Namespace) const;

	/** Handles completion of an entitlement query HTTP request */
	void QueryEntitlements_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

private:
	/** URL for querying entitlements */
	FString QueryEntitlementsUrl;
	
	/** Cached user entitlements */
	FUserEntitlementMap UserEntitlementsMap;

	
	struct FPendingRequest
	{
		FUniqueNetIdString UserId;
		FString Namespace;
	};

	TMap<FHttpRequestPtr, FPendingRequest> EntitlementsRequests;
};
