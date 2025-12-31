#pragma once

#include "AccountServiceMcp.h"
#include "OnlineUserInterface.h"

struct FExternalOnlineAccount
{
	FExternalOnlineAccount(const FString& InType = "", const FString& InId = "", const FString& InToken = "")
		: Type(InType),
		  Id(InId),
		  Token(InToken) {}

	bool operator ==(const FExternalOnlineAccount& Other) const
	{
		return Type == Other.Type && Id == Other.Id && Token == Other.Token;
	}

	FString Type;
	FString Id;
	FString Token;
};

typedef TMap<FString, TArray<FExternalOnlineAccount>> FExternalOnlineAccountMap;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnAddExternalAccountComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FExternalOnlineAccount& /*AccountInfo*/, const FString& /*Error*/);
typedef FOnAddExternalAccountComplete::FDelegate FOnAddExternalAccountCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnQueryExternalAccountsComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FString& /*Error*/);
typedef FOnQueryExternalAccountsComplete::FDelegate FOnQueryExternalAccountsCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FiveParams(FOnQueryUserIdFromDisplayNameComplete, bool /*bSuccess*/, const FUniqueNetId& /*RequestingUserId*/, const FString& /*DisplayName*/, const FUniqueNetId& /*IdentifiedUserId*/, const FString& /*Error*/);
typedef FOnQueryUserIdFromDisplayNameComplete::FDelegate FOnQueryUserIdFromDisplayNameCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnRemoveExternalAccountComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FExternalOnlineAccount& /*AccountInfo*/, const FString& /*Error*/);
typedef FOnRemoveExternalAccountComplete::FDelegate FOnRemoveExternalAccountCompleteDelegate;

class ONLINESUBSYSTEMMCP_API FOnlineAccountMappingMcp : public FAccountServiceMcp
{
	/* Map of external display names to internal Epic IDs per external auth type */
	typedef TMultiMap<FString, TSharedRef<const FUniqueNetId>> FExternalDisplayNameToUserIdMapping;
	/* Map of external IDs to internal Epic IDs per external auth type */
	typedef TMap<FString, TSharedRef<const FUniqueNetId>> FExternalIdToUserIdMapping;

public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineAccountMappingMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineAccountMappingMcp() override {}

	bool GetExternalAccounts(const FUniqueNetId& UserId, TArray<FExternalOnlineAccount>& OutExternalAccounts);
	bool QueryExternalAccounts(const FUniqueNetId& UserId, const FString& ExternalAccountType);
	bool AddExternalAccount(const FUniqueNetId& UserId, const FExternalOnlineAccount& ExternalAccount);
	bool RemoveExternalAccount(const FUniqueNetId& UserId, const FExternalOnlineAccount& ExternalAccount);

	TSharedPtr<const FUniqueNetId> GetExternalIdMapping(const FExternalIdQueryOptions& QueryOptions, const FString& ExternalId);
	void GetExternalIdMappings(const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, TArray<TSharedPtr<const FUniqueNetId>>& OutIds);
	bool QueryExternalIdMappings(const FUniqueNetId& UserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const IOnlineUser::FOnQueryExternalIdMappingsComplete& Delegate);

	bool QueryUserIdFromDisplayName(const FUniqueNetId& RequestingUserId, const FString& DisplayName);


	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnAddExternalAccountComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FExternalOnlineAccount& /*AccountInfo*/, const FString& /*Error*/);
	DEFINE_ONLINE_DELEGATE_THREE_PARAM(OnQueryExternalAccountsComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FString& /*Error*/);
	DEFINE_ONLINE_DELEGATE_FIVE_PARAM(OnQueryUserIdFromDisplayNameComplete, bool /*bSuccess*/, const FUniqueNetId& /*RequestingUserId*/, const FString& /*DisplayName*/, const FUniqueNetId& /*IdentifiedUserId*/, const FString& /*Error*/);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnRemoveExternalAccountComplete, bool /*bSuccess*/, const FUniqueNetId& /*UserId*/, const FExternalOnlineAccount& /*AccountInfo*/, const FString& /*Error*/);

private:
	void AddExternalAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void RemoveExternalAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	void QueryExternalIdMappings_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, int32 RequestIdentifier);
	void QueryExternalAccounts_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	void QueryUserIdFromDisplayName_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

private:
	FString AddExternalAccountUrl;
	FString RemoveExternalAccountUrl;
	FString QueryExternalAccountsUrl;
	FString QueryExternalAccountsByTypeUrl;
	FString QueryDisplayNameUrl;
	FString QueryExternalIdMappingsByIdUrl;
	FString QueryExternalIdMappingsByDisplayNameUrl;
	FExternalOnlineAccountMap ExternalAccountMappings;

	struct FPendingAccountMapping
	{
		FPendingAccountMapping(const FUniqueNetId& InUserId = FUniqueNetIdString(), const FExternalOnlineAccount& InExternalAccount = FExternalOnlineAccount())
			: UserId(InUserId),
			  ExternalAccount(InExternalAccount) {}

		FUniqueNetIdString UserId;
		FExternalOnlineAccount ExternalAccount;
	};

	struct FPendingDisplayNameMapping
	{
		FPendingDisplayNameMapping(const FUniqueNetId& InRequestingUserId = FUniqueNetIdString(), const FString& InDisplayName = "")
			: RequestingUserId(InRequestingUserId),
			  DisplayName(InDisplayName) {}

		FUniqueNetIdString RequestingUserId;
		FString DisplayName;
	};

	struct FPendingExternalIdMappings
	{
		static uint32 NextRequestIdentifier;

		FPendingExternalIdMappings(uint32 InRequestIdentifier, const FUniqueNetId& InUserId, const FExternalIdQueryOptions& InQueryOptions, const TArray<FString>& InExternalIds, const IOnlineUser::FOnQueryExternalIdMappingsComplete& InDelegate)
			: RequestIdentifier(InRequestIdentifier),
			  UserId(InUserId),
			  QueryOptions(InQueryOptions),
			  ExternalIds(InExternalIds),
			  Delegate(InDelegate) {}

		int32 RequestIdentifier;
		FUniqueNetIdString UserId;
		FExternalIdQueryOptions QueryOptions;
		TArray<FString> ExternalIds;
		IOnlineUser::FOnQueryExternalIdMappingsComplete Delegate;
		TArray<FHttpRequestPtr> HttpRequests;
	};

	TMap<FHttpRequestPtr, FPendingAccountMapping> AccountMappingRequests;
	TMap<FHttpRequestPtr, FPendingDisplayNameMapping> DisplayNameMappingRequests;
	TArray<FPendingExternalIdMappings> ExternalIdMappingsRequests;


	/** Cached mappings of external ids to user ids for given auth type */
	TMap<FString, FExternalIdToUserIdMapping> MappedExternalIdsById;

	/** Cached mappings of external display names to user ids for given auth type */
	TMap<FString, FExternalDisplayNameToUserIdMapping> MappedExternalIdsByDisplayName;
};
