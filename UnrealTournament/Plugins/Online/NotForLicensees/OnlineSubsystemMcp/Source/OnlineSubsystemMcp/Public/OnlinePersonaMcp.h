#pragma once

#include "BaseServiceMcp.h"
#include "OnlineUserInterface.h"

struct FMappedUserIdMcp : FOnlineJsonSerializable
{
	FString UserId;
	FString DisplayName;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("id", UserId);
		ONLINE_JSON_SERIALIZE("displayName", DisplayName);
	END_ONLINE_JSON_SERIALIZER
};

/**
 * Online Persona service
 */
class ONLINESUBSYSTEMMCP_API FOnlinePersonaMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePersonaMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlinePersonaMcp() override {}

	/**
	 * Query a user id by display name or email
	 *
	 * @param UserId The user making the request
	 * @param DisplayNameOrEmail The display name or email to query
	 * @param Delegate The delegate to be called when the operation completes
	 *
	 * @return true if the request was started, false otherwise
	 */
	bool QueryUserIdMapping(const FUniqueNetId& UserId, const FString& DisplayNameOrEmail, const IOnlineUser::FOnQueryUserMappingComplete& Delegate);

private:
	void QueryUserIdMapping_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

private:
	FString QueryUserIdMappingUrl;

	struct FPendingUserIdMapping
	{
		FUniqueNetIdString UserId;
		FString DisplayNameOrEmail;
		IOnlineUser::FOnQueryUserMappingComplete Delegate;
	};

	TMap<FHttpRequestPtr, FPendingUserIdMapping> UserIdMappingRequests;
	TMap<FString, FMappedUserIdMcp> MappedUserIds;
};
