#pragma once
#include "AccountServiceMcp.h"
#include "OnlineIdentityInterface.h"
#include "XmppConnection.h"

namespace EAuthTokenKillType
{
	enum Type
	{
		AuthKill_All,
		AuthKill_Others,
		AuthKill_AllAccountClient,
		AuthKill_OthersAccountClient,
		AuthKill_OthersAccountClientService
	};
}

namespace EAuthTokenType
{
	enum Type
	{
		AuthClient,
		AuthUser
	};
}


namespace EAuthTokenState
{
	enum Type
	{
		AuthNotStarted,
		AuthValid,
		AuthInProgress,
		AuthVerify_InProgress,
		AuthRefresh_InProgress,
		AuthFailed
	};
}

namespace EAuthTokenState
{
	const TCHAR* ToString(Type CurrentState);
}


class FAuthTokenPermsMcp : public FOnlineJsonSerializable
{
public:
	FString Resource;
	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("resource", Resource);
	END_ONLINE_JSON_SERIALIZER
};

class ONLINESUBSYSTEMMCP_API FAuthTokenMcp : public FOnlineJsonSerializable
{
public:
	static float VerifyTokenInterval;
	static float RefreshTokenThreshold;
	static float RefreshTokenRetryInterval;
	static int RefreshTokenMaxRetries;

	FString AccessToken;
	FDateTime AccessExpiresUTC;
	double AccessExpires;
	FString Type;
	FString RefreshToken;
	FDateTime RefreshExpiresUTC;
	double RefreshExpires;
	double RefreshRetryCountdown;
	int RefreshRetryAttempts;
	bool bRefreshRetryPending;
	FString AccountId;
	FString ClientId;
	FString ClientService;
	TMap<FString, FString> AdditionalAuthData;
	double VerifyCountdown;
	EAuthTokenState::Type AuthState;
	EAuthTokenType::Type AuthType;
	TArray<FAuthTokenPermsMcp> Perms;

	bool HasValidAccessToken() const
	{
		return AccessToken.Len() > 0 && AccessExpires > 0.0;
	}

	bool HasValidRefreshToken() const
	{
		return RefreshToken.Len() > 0 && RefreshExpires > 0.0;
	}

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("access_token", AccessToken);
		ONLINE_JSON_SERIALIZE("expires_in", AccessExpires);
		ONLINE_JSON_SERIALIZE("expires_at", AccessExpiresUTC);
		ONLINE_JSON_SERIALIZE("token_type", Type);
		ONLINE_JSON_SERIALIZE("refresh_token", RefreshToken);
		ONLINE_JSON_SERIALIZE("refresh_expires", RefreshExpires);
		ONLINE_JSON_SERIALIZE("refresh_expires_at", RefreshExpiresUTC);
		ONLINE_JSON_SERIALIZE("account_id", AccountId);
		ONLINE_JSON_SERIALIZE("client_id", ClientId);
		ONLINE_JSON_SERIALIZE("client_service", ClientService);
		ONLINE_JSON_SERIALIZE_MAP("additionalInformation", AdditionalAuthData);
		ONLINE_JSON_SERIALIZE_ARRAY_SERIALIZABLE("perms", Perms, FAuthTokenPermsMcp);
	END_ONLINE_JSON_SERIALIZER
};

class ONLINESUBSYSTEMMCP_API FAuthTokenVerifyMcp : public FOnlineJsonSerializable
{
public:
	FString ClientId;
	FString ClientService;
	FString AccountId;
	FDateTime AccessExpiresUTC;
	double TokenExpires;
	FString AuthMethod;
	TArray<FAuthTokenPermsMcp> Perms;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("client_id", ClientId);
		ONLINE_JSON_SERIALIZE("client_service", ClientService);
		ONLINE_JSON_SERIALIZE("account_id", AccountId);
		ONLINE_JSON_SERIALIZE("expires_in", TokenExpires);
		ONLINE_JSON_SERIALIZE("expires_at", AccessExpiresUTC);
		ONLINE_JSON_SERIALIZE("auth_method", AuthMethod);
		ONLINE_JSON_SERIALIZE_ARRAY_SERIALIZABLE("perms", Perms, FAuthTokenPermsMcp);
	END_ONLINE_JSON_SERIALIZER
};

class FAuthExternalMcp : public FOnlineJsonSerializable
{
public:
	FString Type;
	FString UserId;
	FDateTime DateAdded;
	FDateTime LastLogin;
	FString Region;
	FString DisplayName;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("type", Type);
		ONLINE_JSON_SERIALIZE("externalAuthId", UserId);
		ONLINE_JSON_SERIALIZE("dateAdded", DateAdded);
		ONLINE_JSON_SERIALIZE("lastLogin", LastLogin);
		ONLINE_JSON_SERIALIZE("regionInfo", Region);
		ONLINE_JSON_SERIALIZE("externalDisplayName", DisplayName);
	END_ONLINE_JSON_SERIALIZER
};

class ONLINESUBSYSTEMMCP_API FUserOnlineAccountMcp : public FUserOnlineAccount
{
public:
	FUserOnlineAccountMcp(const FString& InUserId = "");

	TSharedRef<const FUniqueNetId> UserId;
	bool bHeadless;
	FJsonSerializableKeyValueMap AccountData;
	FAuthTokenMcp AuthToken;
	FAuthTokenMcp AuthTokenPurchase;
	FAuthTokenVerifyMcp AuthTokenVerify;
	FString LastLoginDate;
	FOnlineAccountCredentials AccountCredentials;
	TArray<FAuthExternalMcp> ExternalAuths;

	virtual TSharedRef<const FUniqueNetId> GetUserId() const override;
	virtual FString GetRealName() const override;
	virtual FString GetDisplayName(const FString& Platform = FString()) const override;
	virtual bool GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual FString GetAccessToken() const override;
	virtual bool GetAuthAttribute(const FString& AttrName, FString& OutAttrValue) const override;
	virtual bool SetUserAttribute(const FString& AttrName, const FString& AttrValue) override;
	virtual bool HasPermission(const FString& PermCheck) const;

	int32 SelectCohort(int32 ExperimentId) const;
	FString GetEpicAccountId() const;

private:
	bool GetAccountData(const FString& Key, FString& OutVal) const;
	bool SetAccountData(const FString& Key, const FString& Val);
};

class FAuthExternalRequestMcp : public FOnlineJsonSerializable
{
public:
	FString Type;
	FString ExternalToken;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("authType", Type);
		ONLINE_JSON_SERIALIZE("externalAuthToken", ExternalToken);
	END_ONLINE_JSON_SERIALIZER
};

class FAuthTokenExchangeCodeMcp : public FOnlineJsonSerializable
{
public:
	FString AccessCode;
	double CodeExpires;
	FString FromClientId;
	FString ToClientId;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("code", AccessCode);
		ONLINE_JSON_SERIALIZE("expiresInSeconds", CodeExpires);
		ONLINE_JSON_SERIALIZE("creatingClientId", FromClientId);
		ONLINE_JSON_SERIALIZE("consumingClientId", ToClientId);
	END_ONLINE_JSON_SERIALIZER
};

class FCreateAccountInfoMcp : public FOnlineJsonSerializable
{
public:
	FString DisplayName;
	FString FirstName;
	FString LastName;
	FString Email;
	FAuthExternalRequestMcp ExternalAuth;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("displayName", DisplayName);
		ONLINE_JSON_SERIALIZE("name", FirstName);
		ONLINE_JSON_SERIALIZE("lastName", LastName);
		ONLINE_JSON_SERIALIZE("email", Email);
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("externalAuth", ExternalAuth);
	END_ONLINE_JSON_SERIALIZER
};

class FOnlineKeyValuePairMcp : public FOnlineJsonSerializable
{
public:
	FString Key;
	FString Value;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("value", Value);
		ONLINE_JSON_SERIALIZE("key", Key);
	END_ONLINE_JSON_SERIALIZER
};

struct FClientOnlineAuth
{
	FAuthTokenMcp AuthToken;
	FAuthTokenVerifyMcp AuthTokenVerify;
};

typedef TMap<FString, TSharedRef<FUserOnlineAccountMcp>> FUserOnlineAccountMcpMap;
typedef TMap<FString, TSharedRef<FClientOnlineAuth>> FClientOnlineAccountMcpMap;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnVerifyAuthComplete, bool /*bWasSuccessful*/, const FAuthTokenMcp& /*AuthToken*/, const FAuthTokenVerifyMcp& /*AuthTokenVerify*/, const FString& /*ErrorStr*/);
typedef FOnVerifyAuthComplete::FDelegate FOnVerifyAuthCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnRefreshAuthComplete, bool /*bWasSuccessful*/, const FAuthTokenMcp& /*AuthToken*/, const FAuthTokenMcp& /*AuthTokenRefresh*/, const FString& /*ErrorStr*/);
typedef FOnRefreshAuthComplete::FDelegate FOnRefreshAuthCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnAddExternalAuthComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FAuthExternalMcp& /*NewExternalAuth*/, const FString& /*ErrorStr*/);
typedef FOnAddExternalAuthComplete::FDelegate FOnAddExternalAuthCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnAuthClientComplete, bool /*bWasSuccessful*/, const FString& /*ClientId*/, const FString& /*ErrorStr*/);
typedef FOnAuthClientComplete::FDelegate FOnAuthClientCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAuthPermissionsUpdate, const TSharedRef<FUserOnlineAccountMcp>& /*UserAccount*/);
typedef FOnAuthPermissionsUpdate::FDelegate FOnAuthPermissionsUpdateDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnCreateAccountComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FOnlineAccountCredentials& /*Credentials*/, const FString& /*ErrorStr*/);
typedef FOnCreateAccountComplete::FDelegate FOnCreateAccountCompleteDelegate;

DECLARE_DELEGATE_ThreeParams(FOnGenerateAuthRedirectUrlComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FString& /*RedirectUrl*/);

DECLARE_MULTICAST_DELEGATE_FourParams(FOnGenerateExchangeCodeComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FAuthTokenExchangeCodeMcp& /*ExchangeCode*/, const FString& /*ErrStr*/);
typedef FOnGenerateExchangeCodeComplete::FDelegate FOnGenerateExchangeCodeCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnLoginPurchaseComplete, int /*LocalUserNum*/, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FString& /*ErrorStr*/);
typedef FOnLoginPurchaseComplete::FDelegate FOnLoginPurchaseCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnQueryExternalAuthsComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FString& /*ErrorStr*/);
typedef FOnQueryExternalAuthsComplete::FDelegate FOnQueryExternalAuthsCompleteDelegate;

DECLARE_MULTICAST_DELEGATE_FourParams(FOnRemoveExternalAuthComplete, bool /*bWasSuccessful*/, const FUniqueNetId& /*UserId*/, const FAuthExternalMcp& /**/, const FString& /*ErrorStr*/);
typedef FOnRemoveExternalAuthComplete::FDelegate FOnRemoveExternalAuthCompleteDelegate;

class ONLINESUBSYSTEMMCP_API FOnlineIdentityMcp : public IOnlineIdentity, public FAccountServiceMcp, public TSharedFromThis<FOnlineIdentityMcp, ESPMode::ThreadSafe>
{
private:
	struct FPendingAuthClient
	{
		FString ClientId;
	};

	struct FPendingAuthUser
	{
		int32 LocalUserNum;
		FOnlineAccountCredentials AccountCredentials;
	};

	struct FPendingCreateAccount
	{
		int32 LocalUserNum;
		FCreateAccountInfoMcp AccountInfo;
	};

	struct FPendingExchangeCodeOp
	{
		FUniqueNetIdString UserId;
		FString DestUrl;
		FOnGenerateAuthRedirectUrlComplete Delegate;
	};

	struct FPendingExternalAuthOp
	{
		FUniqueNetIdString UserId;
		FAuthExternalRequestMcp AuthExternalRequest;
		bool bIsLoggingIn;
	};

	struct FPendingLoginStatus
	{
		enum FPendingLoginType
		{
			Info,
			XMPP,
			MetaData,
			ExternalAuths,

			// -----<new login steps can be added above this line>-------------------------------------------------
			Max,

			// First and last required step index for login to pass (anything in between must succeed)
			RequiredSteps_Start = Info,
			RequiredSteps_End = Info,
		};

		struct FPendingLoginElement
		{
			bool bFinished;
			bool bSuccess;
			FString ErrorStr;
		};

		TArray<FPendingLoginElement> Elements;

		bool IsSuccessful()
		{
			int SuccessCount = 0;
			for (int32 Idx = RequiredSteps_Start; Idx <= RequiredSteps_End; Idx++)
			{
				if (Elements[Idx].bSuccess) SuccessCount++;
				else break;
			}
			return SuccessCount > 0;
		}

		void SetElementStatus(const FPendingLoginType& Step, const FPendingLoginElement& Element)
		{
			const int StepIndex = (int)Step;
			check(Elements.IsValidIndex(StepIndex));

			Elements[StepIndex].bFinished = Element.bFinished;
			Elements[StepIndex].bSuccess = Element.bSuccess;
			Elements[StepIndex].ErrorStr = Element.ErrorStr;
		}
	};

	struct FPendingPostUserMetaDataOp
	{
		FUniqueNetIdString UserId;
		FString AttrName;
		FString AttrValue;
	};

	struct FPendingQuerySSODomainsOp
	{
		FUniqueNetIdString UserId;
	};

	struct FPendingQueryUserMetaDataOp
	{
		int32 LocalUserNum;
		FUniqueNetIdString UserId;
		bool bIsLoggingIn;
	};

	struct FPendingToken
	{
		FAuthTokenMcp AuthToken;
	};

	struct FPendingUserInfoOp
	{
		int32 LocalUserNum;
		FUniqueNetIdString UserId;
		bool bIsLoggingIn;
	};

	struct FPendingUserPrivilege
	{
		FUniqueNetIdString UserId;
	};

	typedef TMap<TWeakPtr<IHttpRequest>, FPendingAuthClient> FPendingAuthClientsMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingAuthUser> FPendingAuthUserMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingExternalAuthOp> FPendingExternalAuthsMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingPostUserMetaDataOp> FPendingPostUserMetaDatasMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingQuerySSODomainsOp> FPendingQuerySSODomainsMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingQueryUserMetaDataOp> FPendingQueryUserMetaDatasMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingToken> FPendingTokensMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingUserInfoOp> FPendingUserInfosMap;
	typedef TMap<TWeakPtr<IHttpRequest>, FPendingUserPrivilege> FPendingUserPrivilegesMap;

public:
	FOnlineIdentityMcp(FOnlineSubsystemMcp* InSubsystem);

	virtual void UpdateConfiguration() override;

	bool AddExternalAuth(const FUniqueNetId& LocalUserId, const FOnlineAccountCredentials& ExternalCredentials);
	void AddUserAccount(int LocalUserNum, const FString& AuthTokenJson);
	void AddUserAccount(int LocalUserNum, const FString& UserIdStr, const FString& AuthTokenStr);

	virtual bool AutoLogin(int32 LocalUserNum) override;
	bool CanAutoLogin() const;

	bool CreateAccount(int32 LocalUserNUm, const FCreateAccountInfoMcp& AccountInfo);

	bool DoesURLContainSSODomain(const FString& URL) const;

	virtual void PreUnload() override;
	virtual void Shutdown() override;

	virtual bool Login(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials) override;
	virtual bool Logout(int32 LocalUserNum) override;

	virtual TSharedPtr<FUserOnlineAccount> GetUserAccount(const FUniqueNetId& UserId) const override;

	virtual TArray<TSharedPtr<FUserOnlineAccount>> GetAllUserAccounts() const override;

	virtual TSharedPtr<const FUniqueNetId> GetUniquePlayerId(int32 LocalUserNum) const override;

	virtual TSharedPtr<const FUniqueNetId> CreateUniquePlayerId(uint8* Bytes, int32 Size) override;
	virtual TSharedPtr<const FUniqueNetId> CreateUniquePlayerId(const FString& Str) override;

	virtual ELoginStatus::Type GetLoginStatus(int32 LocalUserNum) const override;
	virtual ELoginStatus::Type GetLoginStatus(const FUniqueNetId& UserId) const override;

	virtual FString GetPlayerNickname(int32 LocalUserNum) const override;
	virtual FString GetPlayerNickname(const FUniqueNetId& UserId) const override;

	virtual FString GetAuthToken(int32 LocalUserNum) const override;

	virtual void GetUserPrivilege(const FUniqueNetId& UserId, EUserPrivileges::Type Privilege, const FOnGetUserPrivilegeCompleteDelegate& Delegate) override;

	virtual FPlatformUserId GetPlatformUserIdFromUniqueNetId(const FUniqueNetId& UniqueNetId) override;

	virtual FString GetAuthType() const override;

	bool RefreshAuth(FAuthTokenMcp& AuthToken);
	bool AuthClient(const FString& ClientId);


	void Tick(float DeltaTime);
	bool IsLocalAuthToken(const FHttpRequestPtr& HttpRequest);
	void HandleConnectionDenied(const FHttpRequestPtr& HttpRequest, const FHttpResponsePtr& HttpResponse, bool bSucceeded, FMcpQueryResult& McpResult);

	void HandleInvalidAuth(FAuthTokenMcp& AuthToken);

	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;

	bool GetLocalUserIdx(const FUniqueNetId& UserId, int32& OutLocalUserIdx) const;
	int GetLocalUserIdx(const FUniqueNetId& UserId) const;
	TSharedPtr<FClientOnlineAuth> GetClientAuthTokenMcp(const FString& ClientId) const;
	FString GetClientAuthTokenStr(const FString& ClientId) const;
	void GetExternalAuths(const FUniqueNetId& LocalUserId, const FString& Type, TArray<FAuthExternalMcp>& OutExternalAuths) const;
	TSharedPtr<FUserOnlineAccountMcp> GetUserAccountMcp(const FUniqueNetId& UserId) const;

	void OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState);
	void OnXmppLoginComplete(const FXmppUserJid& UserJid, bool bWasSuccessful, const FString& Error);
	bool KillAuthSessionById(const FAuthTokenMcp& AuthToken);
	bool KillAuthSessions(const FAuthTokenMcp& AuthToken, EAuthTokenKillType::Type KillType);
	bool VerifyAuth(FAuthTokenMcp& AuthToken);

	void LoginXmpp(const FUniqueNetId& UserId);
	void LogoutXmpp(const FUniqueNetId& UserId);

private:
	void AddExternalAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void ClientAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void CreateAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void GenerateExchangeCode_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void KillAuthSessions_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void Login_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void LoginPurchase_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void PostLoggedInUserMetaData_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QueryAuthSessions_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void RefreshAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void RemoveExternalAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void UserPrivilege_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, EUserPrivileges::Type Privilege, FOnGetUserPrivilegeCompleteDelegate Delegate);
	void VerifyAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QuerySSODomains_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QueryLoggedInUserInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QueryLoggedInUserMetaData_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void QueryExternalAuths_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	bool LogoutInternal(int32 LocalUserNum, const FString& Reason);
	bool PostLoggedInUserMetaData(const FUniqueNetId& UserId, const FString& AttrName, const FString& AttrValue);
	bool QueryAuthSessions(const FAuthTokenMcp& AuthToken);

	static const FString& FilterIdentityResponseString(const FString& ResponseStr);

	FString GetUserTokenGrantPayload(const FOnlineAccountCredentials& AccountCredentials);
	void StartAsyncLoginTasks(int LocalUserNum, const FUniqueNetId& UserId);
	void FinalizeAsyncLoginTasks(const FUniqueNetId& UserId);

	void DumpAuthTokens() const;

	bool QueryLoggedInUserInfo(int LocalUserNum, const FUniqueNetId& UserId, bool bIsLoggingIn);
	bool QueryLoggedInUserMetaData(int LocalUserNum, const FUniqueNetId& UserId, bool bIsLoggingIn);

	bool QueryExternalAuths(const FUniqueNetId& LocalUserId, bool bIsLoggingIn);
	bool RemoveExternalAuth(const FUniqueNetId& LocalUserId, const FOnlineAccountCredentials& ExternalCredentials);

	bool LoginPurchase(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials);

	bool QuerySSODomains(const FUniqueNetId& UserId);

	bool HasValidPurchaseClient() const;

	bool GenerateAuthRedirectUrl(const FUniqueNetId& UserId, const FString& Url, const FOnGenerateAuthRedirectUrlComplete& Delegate, bool bForceRedirect);
	bool GenerateExchangeCode(const FUniqueNetId& UserId);
	bool HasExternalAuth(const FUniqueNetId& LocalUserId, const FString& Type) const;

	void OnAuthClientCompleteForAutoLogin(bool bWasSuccessful, const FString& ClientId, const FString& ErrorStr, int LocalUserNum);

	void TryPendingXmppConnectionNow();

public:
	DEFINE_ONLINE_PLAYER_DELEGATE_THREE_PARAM(MAX_LOCAL_PLAYERS, OnLoginPurchaseComplete, bool, const FUniqueNetId&, const FString&);
	DEFINE_ONLINE_DELEGATE_ONE_PARAM(OnAuthPermissionsUpdate, const TSharedRef<FUserOnlineAccountMcp>&);
	DEFINE_ONLINE_DELEGATE_THREE_PARAM(OnQueryExternalAuthsComplete, bool, const FUniqueNetId&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnAddExternalAuthComplete, bool, const FUniqueNetId&, const FAuthExternalMcp&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnRemoveExternalAuthComplete, bool, const FUniqueNetId&, const FAuthExternalMcp&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnCreateAccountComplete, bool, const FUniqueNetId&, FOnlineAccountCredentials&, const FString&);
	DEFINE_ONLINE_DELEGATE_THREE_PARAM(OnAuthClientComplete, bool, const FString&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnGenerateExchangeCodeComplete, bool, const FUniqueNetId&, const FAuthTokenExchangeCodeMcp&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnVerifyAuthComplete, bool, const FAuthTokenMcp&, const FAuthTokenVerifyMcp&, const FString&);
	DEFINE_ONLINE_DELEGATE_FOUR_PARAM(OnRefreshAuthComplete, bool, const FAuthTokenMcp&, const FAuthTokenMcp&, const FString&);

private:
	float XmppReconnectCountdown;
	float ReconnectXmppRetryTime;

	FString VerifyTokenUrl;
	FString GrantTokenUrl;
	FString ExchangeTokenUrl;
	FString KillSessionsUrl;
	FString QuerySessionsUrl;
	FString QueryUserInfoUrl;
	FString QueryOrPostUserMetaDataUrl;
	FString QueryBuildVersionUrl;
	FString QuerySSODomainsUrl;
	FString QueryExternalAuthsUrl;
	FString AddExternalAuthsUrl;
	FString RemoveExternalAuthsUrl;
	FString CreateAccountUrl;
	FString ExchangeRedirectUrl;

	bool bAllowMultiLogin;
	bool bShouldReconnectXmpp;

	FUserOnlineAccountMcpMap UserAccounts;
	TMap<int, TSharedPtr<const FUniqueNetId>> UserIds;
	FClientOnlineAccountMcpMap ClientAuths;

	FPendingAuthUserMap UserAuthRequests;
	FPendingAuthClientsMap ClientAuthRequests;
	FPendingUserInfosMap UserInfoRequests;
	FPendingUserPrivilegesMap UserPrivilegeRequests;
	FPendingQueryUserMetaDatasMap UserQueryMetaDataRequests;
	FPendingPostUserMetaDatasMap UserPostMetaDataRequests;
	FPendingQuerySSODomainsMap QuerySSODomainsRequests;
	FPendingExternalAuthsMap ExternalAuthRequests;

	FPendingTokensMap UserTokenRequests;
	FPendingTokensMap ClientTokenRequests;

	TMap<FHttpRequestPtr, FPendingExchangeCodeOp> ExchangeTokenRequests;
	TMap<FHttpRequestPtr, FPendingCreateAccount> CreateAccountRequests;

	TMap<FString, FPendingLoginStatus> PendingLoginStatusMap;

	TArray<FString> SSODomains;

	FDelegateHandle OnAuthClientCompleteForAutoLoginDelegateHandle;
	FDelegateHandle OnXmppLogingChangedDelegateHandle;
	FDelegateHandle OnXmppLogingCompleteDelegateHandle;
	bool bShouldBeLoggedInToXmpp;
};
