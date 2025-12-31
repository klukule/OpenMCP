#pragma once

#include "AccountServiceMcp.h"
#include "OnlineUserInterface.h"

class FOnlineUserInfoMcp : public FOnlineUser
{
public:
	FOnlineUserInfoMcp(const FString& InUserId)
		: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& Platform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual bool GetAccountData(const FString& Key, FString& OutVal) const;

private:
	TSharedRef<FUniqueNetId> UserId;
	FJsonSerializableKeyValueMap AccountData;

	friend class FOnlineUsersMcp;
};

typedef TSharedRef<FOnlineUserInfoMcp> FOnlineUserInfoMcpRef;
typedef TMap<FString, TArray<FOnlineUserInfoMcpRef>> FOnlineUserMcpMap;

/**
 * TArray helper for IndexOfByPredicate() function
 */
struct FOnlineUserInfoMcpMatcher
{
private:
	/** Target for comparison in the TArray */
	const FOnlineUserInfoMcpRef& UserInfoTarget;

public:
	FOnlineUserInfoMcpMatcher(FOnlineUserInfoMcpRef InUserInfoTarget) :
		UserInfoTarget(InUserInfoTarget) {}

	/**
	 * Match a given User Info against the one stored in this struct
	 *
	 * @return true if they are an exact match, false otherwise
	 */
	bool operator()(FOnlineUserInfoMcpRef Candidate) const
	{
		return UserInfoTarget->GetUserId() == Candidate->GetUserId();
	}
};

class FOnlineUsersMcp : public IOnlineUser, public FAccountServiceMcp, public TSharedFromThis<FOnlineUsersMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineUsersMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineUsersMcp() override {}


	virtual bool QueryUserInfo(int32 LocalUserNum, const TArray<TSharedRef<const FUniqueNetId>>& UserIds) override;
	virtual bool GetAllUserInfo(int32 LocalUserNum, TArray<TSharedRef<class FOnlineUser>>& OutUsers) override;
	virtual TSharedPtr<FOnlineUser> GetUserInfo(int32 LocalUserNum, const FUniqueNetId& UserId) override;
	virtual bool QueryUserIdMapping(const FUniqueNetId& UserId, const FString& DisplayNameOrEmail, const FOnQueryUserMappingComplete& Delegate = FOnQueryUserMappingComplete()) override;
	virtual bool QueryExternalIdMappings(const FUniqueNetId& UserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const FOnQueryExternalIdMappingsComplete& Delegate = FOnQueryExternalIdMappingsComplete()) override;
	virtual void GetExternalIdMappings(const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, TArray<TSharedPtr<const FUniqueNetId>>& OutIds) override;
	virtual TSharedPtr<const FUniqueNetId> GetExternalIdMapping(const FExternalIdQueryOptions& QueryOptions, const FString& ExternalId) override;

private:
	void QueryUserInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	bool ValidateRequest(int32 LocalUserNum, TSharedPtr<const FUniqueNetId>& OutUserId, FString& OutErrorStr);
	void HandleSanitizedMessage(bool bSuccess, const TArray<FString>& SanitizedMessages, int32 LocalUserNum, TArray<FString> SanitizingNames);

	struct FPendingUserOp
	{
		int32 LocalUserNum;
		TArray<TSharedRef<const FUniqueNetId>> UserIds;
	};

	struct FUserPendingSanitizationInfo
	{
		FUserPendingSanitizationInfo(FOnlineUserInfoMcpRef InUserInfo)
			: User(InUserInfo) {}

		FOnlineUserInfoMcpRef User;
		TMap<FString, FString> DisplayNames;
	};

	FString QueryUserAccountsUrl;
	FOnlineUserMcpMap UsersMap;
	TMap<FHttpRequestPtr, FPendingUserOp> PendingRequests;
	TArray<TSharedRef<const FUniqueNetId>> RecentlyCompletedUserIds;
	TArray<FUserPendingSanitizationInfo> UsersPendingSanitization;
};
