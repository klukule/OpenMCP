#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineIdentityMcp.h"

#include "GenericPlatformHttp.h"
#include "ScopeExit.h"

namespace OSSConsoleVariables
{
	// CVars
	TAutoConsoleVariable<int32> CVarVerboseIdentityPayloads(
		TEXT("OSS.VerboseIdentityPayloads"),
		1,
		TEXT("Enables verbose payloads\n1 Enables logging. 0 disables logging.")
		TEXT("1 Enabled. 0 Disabled."),
		ECVF_Default);
}

float FAuthTokenMcp::VerifyTokenInterval = 60.0f;
float FAuthTokenMcp::RefreshTokenThreshold = 100.0f;
float FAuthTokenMcp::RefreshTokenRetryInterval = 0.0f;
int FAuthTokenMcp::RefreshTokenMaxRetries = 0;

class FCreateAccountResultInfoMcp : public FOnlineJsonSerializable
{
public:
	FString Id;
	bool bHeadless;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("id", Id);
		ONLINE_JSON_SERIALIZE("headless", bHeadless);
	END_ONLINE_JSON_SERIALIZER
};

class FCreateAccountResultMcp : public FOnlineJsonSerializable
{
public:
	FCreateAccountResultInfoMcp AccountInfo;
	FString InternalAuthKey;
	FAuthTokenMcp AuthToken;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("accountInfo", AccountInfo);
		ONLINE_JSON_SERIALIZE("internalAuthKey", InternalAuthKey);
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("oauthSession", AuthToken);
	END_ONLINE_JSON_SERIALIZER
};

const TCHAR* EAuthTokenState::ToString(EAuthTokenState::Type CurrentState)
{
	switch (CurrentState)
	{
	case AuthNotStarted:
		return TEXT("NotStarted");
	case AuthValid:
		return TEXT("Valid");
	case AuthInProgress:
		return TEXT("InProgress");;
	case AuthVerify_InProgress:
		return TEXT("Verify_InProgress");
	case AuthRefresh_InProgress:
		return TEXT("Refresh_InProgress");
	case AuthFailed:
		return TEXT("Failed");
	default:
		return TEXT("Unknown");
	}
}

static FString GetAuthTokenMcpDebugString(const FAuthTokenMcp& AuthToken)
{
	const FString TokenType = AuthToken.AccountId.IsEmpty() ? TEXT("Client") : TEXT("User");
	const FString AccountId = FString::Printf(TEXT("AccountId: %s"), AuthToken.AccountId.IsEmpty() ? TEXT("Unknown") : *AuthToken.AccountId);
	const FString RefreshStr = AuthToken.AuthType == EAuthTokenType::AuthUser ? *FString::Printf(TEXT("Refresh[Expires: %s Remaining: %0.2f]"), *AuthToken.RefreshExpiresUTC.ToString(), AuthToken.RefreshExpires) : TEXT("Unknown");
	return FString::Printf(TEXT("%s ClientId: %s %s Access[Expires: %s Remaining: %0.2f] %s State: %s"), *TokenType, *AuthToken.ClientId, *AccountId, *AuthToken.AccessExpiresUTC.ToString(), AuthToken.AccessExpires, *RefreshStr, EAuthTokenState::ToString(AuthToken.AuthState));
}

static FString GetAuthTokenVerifyMcpDebugString(const FAuthTokenVerifyMcp& AuthToken)
{
	const FString TokenType = AuthToken.AccountId.IsEmpty() ? TEXT("Client") : TEXT("User");
	const FString AccountId = FString::Printf(TEXT("AccountId: %s"), AuthToken.AccountId.IsEmpty() ? TEXT("Unknown") : *AuthToken.AccountId);
	return FString::Printf(TEXT("%s ClientId: %s %s Access[Expires: %s Remaining: %0.2f] Method: %s"), *TokenType, *AuthToken.ClientId, *AccountId, *AuthToken.AccessExpiresUTC.ToString(), AuthToken.TokenExpires, *AuthToken.AuthMethod);
}

FUserOnlineAccountMcp::FUserOnlineAccountMcp(const FString& InUserId)
	: UserId(MakeShared<FUniqueNetIdString>(InUserId)),
	  bHeadless(false),
	  AuthToken(),
	  AuthTokenPurchase(),
	  AuthTokenVerify() {}

TSharedRef<const FUniqueNetId> FUserOnlineAccountMcp::GetUserId() const
{
	return UserId;
}

FString FUserOnlineAccountMcp::GetRealName() const
{
	return AccountData.FindRef(TEXT("name"));
}

FString FUserOnlineAccountMcp::GetDisplayName(const FString& Platform) const
{
	return AccountData.FindRef(TEXT("displayName"));
}

bool FUserOnlineAccountMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return GetAccountData(AttrName, OutAttrValue);
}

FString FUserOnlineAccountMcp::GetAccessToken() const
{
	return AuthToken.AccessToken;
}

bool FUserOnlineAccountMcp::GetAuthAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	if (AttrName == TEXT("refresh_token"))
	{
		OutAttrValue = AuthToken.RefreshToken;
		return true;
	}

	OutAttrValue = AuthToken.AdditionalAuthData.FindRef(AttrName);
	return HasPermission(AttrName);
}

bool FUserOnlineAccountMcp::SetUserAttribute(const FString& AttrName, const FString& AttrValue)
{
	return SetAccountData(AttrName, AttrValue);
}

static int32 SelectCohortForAccount(const FUniqueNetId& NetId, int32 ExperimentId)
{
	check(ExperimentId >= 1000);
	const int NumPossibleCohorts = ExperimentId / 1000;
	check(NumPossibleCohorts >= 1);

	const TStringConversion<FTCHARToUTF8_Convert> Bytes(*NetId.ToString());

	FMD5 Hasher;
	Hasher.Update((const uint8*)&ExperimentId, 3); // Decomp here has 3
	Hasher.Update((const uint8*)Bytes.Get(), Bytes.Length());

	uint8 Checksum[16];
	Hasher.Final(Checksum);

	return (Checksum[2] | ((Checksum[1] | (Checksum[0] << 8)) << 8)) % NumPossibleCohorts;
}

int32 FUserOnlineAccountMcp::SelectCohort(int32 ExperimentId) const
{
	return SelectCohortForAccount(*UserId, ExperimentId);
}

FString FUserOnlineAccountMcp::GetEpicAccountId() const
{
	return UserId->ToString();
}

bool FUserOnlineAccountMcp::GetAccountData(const FString& Key, FString& OutVal) const
{
	const FString* Found = AccountData.Find(Key);
	if (Found)
	{
		OutVal = *Found;
		return true;
	}
	return false;
}

bool FUserOnlineAccountMcp::SetAccountData(const FString& Key, const FString& Val)
{
	if (Val.IsEmpty()) return false;
	AccountData.FindOrAdd(Key) = Val;
	return true;
}

bool FUserOnlineAccountMcp::HasPermission(const FString& PermCheck) const
{
	for (const FAuthTokenPermsMcp& Perm : AuthToken.Perms)
	{
		if (Perm.Resource.Equals(PermCheck, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

FOnlineIdentityMcp::FOnlineIdentityMcp(FOnlineSubsystemMcp* InSubsystem)
	: FAccountServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineIdentityMcp")),
	  VerifyTokenUrl(TEXT("/api/oauth/verify")),
	  GrantTokenUrl(TEXT("/api/oauth/token")),
	  ExchangeTokenUrl(TEXT("/api/oauth/exchange")),
	  KillSessionsUrl(TEXT("/api/oauth/sessions/kill")),
	  QuerySessionsUrl(TEXT("/api/oauth/sessions")),
	  QueryUserInfoUrl(TEXT("/api/public/account/`id")),
	  QueryOrPostUserMetaDataUrl(TEXT("/api/accounts/`id/metadata")),
	  QueryBuildVersionUrl(TEXT("/api/versioncheck?version=`ver")),
	  QuerySSODomainsUrl(TEXT("/api/epicdomains/ssodomains")),
	  QueryExternalAuthsUrl(TEXT("/api/public/account/`id/externalAuths")),
	  AddExternalAuthsUrl(TEXT("/api/public/account/`id/externalAuths")),
	  RemoveExternalAuthsUrl(TEXT("/api/public/account/`id/externalAuths/`type")),
	  CreateAccountUrl(TEXT("/api/public/account")),
	  ExchangeRedirectUrl(TEXT("/exchange?exchangeCode=`code&redirectUrl=`desturl")),
	  XmppReconnectCountdown(-1.0f),
	  ReconnectXmppRetryTime(30.0f),
	  bAllowMultiLogin(false),
	  bShouldBeLoggedInToXmpp(false),
	  bShouldReconnectXmpp(false)
{
	GConfig->GetString(*IniSectionName, TEXT("VerifyTokenUrl"), VerifyTokenUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("GrantTokenUrl"), GrantTokenUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("ExchangeTokenUrl"), ExchangeTokenUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("KillSessionsUrl"), KillSessionsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QuerySessionsUrl"), QuerySessionsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryUserInfoUrl"), QueryUserInfoUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryOrPostUserMetaDataUrl"), QueryOrPostUserMetaDataUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryBuildVersionUrl"), QueryBuildVersionUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QuerySSODomainsUrl"), QuerySSODomainsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryExternalAuthsUrl"), QueryExternalAuthsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("AddExternalAuthsUrl"), AddExternalAuthsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("RemoveExternalAuthsUrl"), RemoveExternalAuthsUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("CreateAccountUrl"), CreateAccountUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("ExchangeRedirectUrl"), ExchangeRedirectUrl, GEngineIni);
}

void FOnlineIdentityMcp::UpdateConfiguration()
{
	FAccountServiceMcp::UpdateConfiguration();
	GConfig->GetFloat(*IniSectionName, TEXT("VerifyTokenInterval"), FAuthTokenMcp::VerifyTokenInterval, GEngineIni);

	GConfig->GetFloat(*IniSectionName, TEXT("RefreshTokenTheshold"), FAuthTokenMcp::RefreshTokenThreshold, GEngineIni);
	GConfig->GetFloat(*IniSectionName, TEXT("RefreshTokenThreshold"), FAuthTokenMcp::RefreshTokenThreshold, GEngineIni);

	GConfig->GetFloat(*IniSectionName, TEXT("RefreshTokenRetryInterval"), FAuthTokenMcp::RefreshTokenRetryInterval, GEngineIni);
	GConfig->GetInt(*IniSectionName, TEXT("RefreshTokenMaxRetries"), FAuthTokenMcp::RefreshTokenMaxRetries, GEngineIni);

	GConfig->GetBool(*IniSectionName, TEXT("bAllowMultiLogin"), bAllowMultiLogin, GEngineIni);
	GConfig->GetBool(*IniSectionName, TEXT("bShouldReconnectXmpp"), bShouldReconnectXmpp, GEngineIni);
	GConfig->GetFloat(*IniSectionName, TEXT("ReconnectXmppRetryTime"), ReconnectXmppRetryTime, GEngineIni);
}

bool FOnlineIdentityMcp::AddExternalAuth(const FUniqueNetId& LocalUserId, const FOnlineAccountCredentials& ExternalCredentials)
{
	FString UserAuth;
	FString ErrorStr;
	if (GetUserAuth(LocalUserId, UserAuth))
	{
		if (ExternalCredentials.Type.IsEmpty() || ExternalCredentials.Token.IsEmpty())
		{
			ErrorStr = TEXT("No valid credentials for external account");
		}
	}
	else
	{
		ErrorStr = TEXT("No auth for user");
	}

	if (!ErrorStr.IsEmpty())
	{
		TriggerOnAddExternalAuthCompleteDelegates(false, LocalUserId, FAuthExternalMcp(), ErrorStr);
		return false;
	}

	FAuthExternalRequestMcp AuthExternalInfo;
	AuthExternalInfo.Type = ExternalCredentials.Type;
	AuthExternalInfo.ExternalToken = ExternalCredentials.Token;

	TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	ExternalAuthRequests.Add(HttpRequest, {FUniqueNetIdString(LocalUserId), AuthExternalInfo, false});

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::AddExternalAuth_HttpRequestComplete);

	HttpRequest->SetURL(GetBaseUrl() + AddExternalAuthsUrl.Replace(TEXT("`id"), *LocalUserId.ToString()));
	HttpRequest->SetVerb(TEXT("POST"));

	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), *UserAuth);

	HttpRequest->SetContentAsString(AuthExternalInfo.ToJson());

	UE_LOG_ONLINE(Verbose, TEXT("Starting AddExternalAuth request."));

	return HttpRequest->ProcessRequest();
}

void FOnlineIdentityMcp::AddUserAccount(int LocalUserNum, const FString& AuthTokenJson)
{
	FAuthTokenMcp AuthToken;
	if (!AuthToken.FromJson(AuthTokenJson) || AuthToken.AccountId.IsEmpty() || AuthToken.AccessToken.IsEmpty())
	{
		UE_LOG_ONLINE(Verbose, TEXT("Could not parse Json auth token from json=%s"), *AuthTokenJson);
		return;
	}

	const TSharedRef<FUserOnlineAccountMcp>& NewAccount = UserAccounts.Add(AuthToken.AccountId, MakeShared<FUserOnlineAccountMcp>(AuthToken.AccountId));
	UserIds.Add(LocalUserNum, NewAccount->GetUserId());
}

void FOnlineIdentityMcp::AddUserAccount(const int LocalUserNum, const FString& UserIdStr, const FString& AuthTokenStr)
{
	if (UserIdStr.IsEmpty() || AuthTokenStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("No valid user id or token id=%s token=%s"), *UserIdStr, *AuthTokenStr);
		return;
	}

	const TSharedRef<FUserOnlineAccountMcp>& NewAccount = UserAccounts.Add(UserIdStr, MakeShared<FUserOnlineAccountMcp>(UserIdStr));

	NewAccount->AuthToken.ClientId = McpSubsystem->GetClientId();
	NewAccount->AuthToken.AccountId = UserIdStr;
	NewAccount->AuthToken.AccessToken = AuthTokenStr;

	UserIds.Add(LocalUserNum, NewAccount->GetUserId());
}

bool FOnlineIdentityMcp::AutoLogin(int32 LocalUserNum)
{
	// Handle dedicated server auto login through client credentials
	if (McpSubsystem->IsDedicated())
	{
		OnAuthClientCompleteForAutoLoginDelegateHandle = AddOnAuthClientCompleteDelegate_Handle(FOnAuthClientCompleteDelegate::CreateRaw(this, &FOnlineIdentityMcp::OnAuthClientCompleteForAutoLogin, LocalUserNum));

		AddUserAccount(0, FGuid::NewGuid().ToString(), TEXT("DedicatedServer"));
		return AuthClient(McpSubsystem->GetClientId());
	}
	else
	{
		FString LoginStr;
		FString AuthTokenStr;
		FString AuthJsonStr;
		FString PasswordStr;
		FString TypeStr;
		FString ErrorStr;

		FParse::Value(FCommandLine::Get(), TEXT("AUTH_LOGIN="), LoginStr);
		FParse::Value(FCommandLine::Get(), TEXT("AUTH_TICKET="), AuthTokenStr);
		FParse::Value(FCommandLine::Get(), TEXT("AUTH_JSON="), AuthJsonStr);
		FParse::Value(FCommandLine::Get(), TEXT("AUTH_PASSWORD="), PasswordStr);
		FParse::Value(FCommandLine::Get(), TEXT("AUTH_TYPE="), TypeStr);

		// Missing username
		if (LoginStr.IsEmpty())
		{
			ErrorStr = TEXT("missing AUTH_LOGIN=<login id>.");
		}
		// Missing password and ticket (at least one is required)
		else if (AuthJsonStr.IsEmpty() && PasswordStr.IsEmpty())
		{
			ErrorStr = TEXT("missing AUTH_PASSWORD=<password> or AUTH_TICKET=<auth ticket>.");
		}
		// Missing login type when password is provided
		else if (!PasswordStr.IsEmpty() && TypeStr.IsEmpty())
		{
			ErrorStr = TEXT("missing AUTH_TYPE=<type>.");
		}
		// Handle auto login with ticket or json token (provided by launcher through exchange code grant)
		else if (!AuthTokenStr.IsEmpty() || !AuthJsonStr.IsEmpty())
		{
			if (!AuthTokenStr.IsEmpty())
			{
				AddUserAccount(LocalUserNum, LoginStr, AuthTokenStr);
			}
			else if (!AuthJsonStr.IsEmpty())
			{
				AddUserAccount(LocalUserNum, AuthJsonStr);
			}

			const TSharedPtr<const FUniqueNetId> UserId = GetUniquePlayerId(LocalUserNum);
			if (UserId.IsValid())
			{
				StartAsyncLoginTasks(LocalUserNum, *UserId);
				return true;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("cant create account for AUTH_LOGIN=%s"), *LoginStr);
			}
		}
		// Handle raw login credentials
		else
		{
			return Login(LocalUserNum, FOnlineAccountCredentials(TypeStr, LoginStr, PasswordStr));
		}

		if (!ErrorStr.IsEmpty())
		{
			UE_LOG_ONLINE(Warning, TEXT("AutoLogin failed. %s"), *ErrorStr);
		}
		return false;
	}
}

bool FOnlineIdentityMcp::CanAutoLogin() const
{
	FString LoginStr;
	FString AuthTokenStr;
	FString AuthJsonStr;
	FString PasswordStr;
	FString TypeStr;

	FParse::Value(FCommandLine::Get(), TEXT("AUTH_LOGIN="), LoginStr);
	FParse::Value(FCommandLine::Get(), TEXT("AUTH_TICKET="), AuthTokenStr);
	FParse::Value(FCommandLine::Get(), TEXT("AUTH_JSON="), AuthJsonStr);
	FParse::Value(FCommandLine::Get(), TEXT("AUTH_PASSWORD="), PasswordStr);
	FParse::Value(FCommandLine::Get(), TEXT("AUTH_TYPE="), TypeStr);

	// Need login and either token (raw or json) or password+type
	const bool bHasToken = !AuthJsonStr.IsEmpty() || !AuthTokenStr.IsEmpty();
	const bool bHasPassword = !PasswordStr.IsEmpty() && !TypeStr.IsEmpty();
	return !LoginStr.IsEmpty() && (bHasToken || bHasPassword);
}

bool FOnlineIdentityMcp::CreateAccount(int32 LocalUserNUm, const FCreateAccountInfoMcp& AccountInfo)
{
	FString ErrorStr;

	FPendingCreateAccount PendingOp;
	PendingOp.LocalUserNum = LocalUserNUm;
	PendingOp.AccountInfo = AccountInfo;

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	CreateAccountRequests.Add(HttpRequest, PendingOp);

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::CreateAccount_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + CreateAccountUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetVerb(TEXT("POST"));

	const FString Payload = AccountInfo.ToJson();
	HttpRequest->SetContentAsString(Payload);
	UE_LOG_ONLINE(Verbose, TEXT("Starting CreateAccount request. url=%s"), *HttpRequest->GetURL());

	FString ClientId = McpSubsystem->GetClientId();
	return McpSubsystem->ProcessRequestAsClient(*this, ClientId, HttpRequest, ErrorStr);
}

bool FOnlineIdentityMcp::DoesURLContainSSODomain(const FString& URL) const
{
	FString Domain = URL;

	// Trim off protocol
	const int32 ProtocolIdx = Domain.Find(TEXT("://"));
	if (ProtocolIdx != INDEX_NONE) Domain = Domain.Mid(ProtocolIdx + 3);

	// Trim off path
	const int32 SlashIdx = Domain.Find(TEXT("/"));
	if (SlashIdx != INDEX_NONE) Domain = Domain.Left(SlashIdx);

	// Trim off query
	const int32 QueryIdx = Domain.Find(TEXT("?"));
	if (QueryIdx != INDEX_NONE) Domain = Domain.Left(QueryIdx);

	return SSODomains.Contains(Domain);
}

void FOnlineIdentityMcp::PreUnload()
{
	FAccountServiceMcp::PreUnload();

#define CLEAR_PENDING_REQUESTS_WEAK(MapName) \
	for (auto Pair : MapName) \
	{ \
		if (Pair.Key.IsValid()) \
		{ \
			Pair.Key.Pin()->CancelRequest(); \
		} \
	} \
	MapName.Empty();
#define CLEAR_PENDING_REQUESTS(MapName) \
	for (auto Pair : MapName) \
	{ \
		if (Pair.Key.IsValid()) \
		{ \
			Pair.Key->CancelRequest(); \
		} \
	} \
	MapName.Empty();

	CLEAR_PENDING_REQUESTS_WEAK(UserAuthRequests);
	CLEAR_PENDING_REQUESTS_WEAK(ClientAuthRequests);
	CLEAR_PENDING_REQUESTS_WEAK(UserInfoRequests);
	CLEAR_PENDING_REQUESTS_WEAK(UserQueryMetaDataRequests);
	CLEAR_PENDING_REQUESTS_WEAK(UserPrivilegeRequests);
	CLEAR_PENDING_REQUESTS_WEAK(UserPostMetaDataRequests);
	CLEAR_PENDING_REQUESTS_WEAK(QuerySSODomainsRequests);
	CLEAR_PENDING_REQUESTS_WEAK(ExternalAuthRequests);
	CLEAR_PENDING_REQUESTS_WEAK(UserTokenRequests);
	CLEAR_PENDING_REQUESTS_WEAK(ClientTokenRequests);

	CLEAR_PENDING_REQUESTS(ExchangeTokenRequests);
	CLEAR_PENDING_REQUESTS(CreateAccountRequests);

#undef CLEAR_PENDING_REQUESTS_WEAK
#undef CLEAR_PENDING_REQUESTS
}

void FOnlineIdentityMcp::Shutdown()
{
	FAccountServiceMcp::Shutdown();

	for (int LocalPlayerNum = 0; LocalPlayerNum < MAX_LOCAL_PLAYERS; ++LocalPlayerNum)
	{
		const TSharedPtr<const FUniqueNetId> CurrentUniqueId = GetUniquePlayerId(0);
		if (CurrentUniqueId.IsValid())
		{
			LogoutXmpp(*CurrentUniqueId);
		}
	}

	UserAccounts.Empty();
	UserIds.Empty();
	ClientAuths.Empty();
}

bool FOnlineIdentityMcp::Login(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials)
{
	FString ErrorStr;
	if (LocalUserNum >= MAX_LOCAL_PLAYERS)
	{
		ErrorStr = FString::Printf(TEXT("Invalid LocalUserNum=%d"), LocalUserNum);
	}
	else if (!AccountCredentials.Token.IsEmpty())
	{
		// Check if we have pending auth request for this user
		for (const auto Pair : UserAuthRequests)
		{
			if (Pair.Value.LocalUserNum == LocalUserNum)
			{
				ErrorStr = FString::Printf(TEXT("Already pending user info for user=%s type=%s"), *McpSubsystem->FilterResponseStr(AccountCredentials.Id), *AccountCredentials.Type);
				break;
			}
		}

		if (ErrorStr.IsEmpty())
		{
			for (const auto Pair : UserQueryMetaDataRequests)
			{
				if (Pair.Value.LocalUserNum == LocalUserNum)
				{
					ErrorStr = FString::Printf(TEXT("Already pending user meta data for user=%s type=%s"), *McpSubsystem->FilterResponseStr(AccountCredentials.Id), *AccountCredentials.Type);
					break;
				}
			}
		}
	}
	else
	{
		ErrorStr = TEXT("Empty auth token");
	}

	if (ErrorStr.IsEmpty())
	{
		TSharedPtr<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserAuthRequests.Add(HttpRequest, {LocalUserNum, AccountCredentials});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::Login_HttpRequestComplete);

		FString RequestUrl = GetBaseUrl() + GrantTokenUrl;
		HttpRequest->SetURL(RequestUrl);
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
		HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
		HttpRequest->SetVerb(TEXT("POST"));
		HttpRequest->SetHeader(TEXT("Authorization"), *GetBasicAuth(McpSubsystem->GetClientId()));
		HttpRequest->SetContentAsString(GetUserTokenGrantPayload(AccountCredentials));

		UE_LOG_ONLINE(Verbose, TEXT("Sending Login request. url=%s, type=%s, id=%s"), *RequestUrl, *AccountCredentials.Type, *McpSubsystem->FilterResponseStr(AccountCredentials.Id));

		return HttpRequest->ProcessRequest();
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Login request failed. %s"), *ErrorStr);
		TriggerOnLoginCompleteDelegates(LocalUserNum, false, FUniqueNetIdString(), ErrorStr);
		return false;
	}
}

bool FOnlineIdentityMcp::Logout(int32 LocalUserNum)
{
	return LogoutInternal(LocalUserNum, TEXT("Logout requested"));
}

TSharedPtr<FUserOnlineAccount> FOnlineIdentityMcp::GetUserAccount(const FUniqueNetId& UserId) const
{
	return GetUserAccountMcp(UserId);
}

TArray<TSharedPtr<FUserOnlineAccount>> FOnlineIdentityMcp::GetAllUserAccounts() const
{
	TArray<TSharedPtr<FUserOnlineAccount>> Accounts;
	for (const TPair<FString, TSharedRef<FUserOnlineAccountMcp>>& Pair : UserAccounts)
	{
		Accounts.Add(Pair.Value);;
	}
	return Accounts;
}

TSharedPtr<const FUniqueNetId> FOnlineIdentityMcp::GetUniquePlayerId(int32 LocalUserNum) const
{
	if (LocalUserNum >= MAX_LOCAL_PLAYERS || UserIds.Num() == 0) return nullptr;

	const TSharedPtr<const FUniqueNetId>* FoundId = UserIds.Find(LocalUserNum);
	return (FoundId != nullptr) ? *FoundId : nullptr;
}

TSharedPtr<const FUniqueNetId> FOnlineIdentityMcp::CreateUniquePlayerId(uint8* Bytes, int32 Size)
{
	if (Bytes && Size > 0)
	{
		FString StrId = FString(UTF8_TO_TCHAR(Bytes));
		return MakeShared<FUniqueNetIdString>(StrId);
	}
	return nullptr;
}

TSharedPtr<const FUniqueNetId> FOnlineIdentityMcp::CreateUniquePlayerId(const FString& Str)
{
	return MakeShared<FUniqueNetIdString>(Str);
}

ELoginStatus::Type FOnlineIdentityMcp::GetLoginStatus(int32 LocalUserNum) const
{
	if (McpSubsystem->IsDedicated())
	{
		const TSharedRef<FClientOnlineAuth>* Auth = ClientAuths.Find(McpSubsystem->GetClientId());
		if (Auth && (*Auth)->AuthToken.AuthState != EAuthTokenState::AuthFailed)
		{
			return ELoginStatus::LoggedIn;
		}
	}
	else
	{
		const TSharedPtr<const FUniqueNetId> UserId = GetUniquePlayerId(LocalUserNum);
		if (UserId.IsValid())
		{
			const TSharedRef<FUserOnlineAccountMcp>* UserAccountPtr = UserAccounts.Find(UserId->ToString());
			if (UserAccountPtr)
			{
				const TSharedRef<FUserOnlineAccountMcp> UserAccount = *UserAccountPtr;
				if (!UserAccount->AuthToken.AccessToken.IsEmpty() && UserAccount->AuthToken.AuthState != EAuthTokenState::AuthFailed)
				{
					return ELoginStatus::LoggedIn;
				}
			}
		}
	}
	return ELoginStatus::NotLoggedIn;
}

ELoginStatus::Type FOnlineIdentityMcp::GetLoginStatus(const FUniqueNetId& UserId) const
{
	if (McpSubsystem->IsDedicated())
	{
		const TSharedRef<FClientOnlineAuth>* Auth = ClientAuths.Find(McpSubsystem->GetClientId());
		if (Auth && (*Auth)->AuthToken.AuthState != EAuthTokenState::AuthFailed)
		{
			return ELoginStatus::LoggedIn;
		}
	}
	else
	{
		const TSharedRef<FUserOnlineAccountMcp>* UserAccountPtr = UserAccounts.Find(UserId.ToString());
		if (UserAccountPtr)
		{
			const TSharedRef<FUserOnlineAccountMcp> UserAccount = *UserAccountPtr;
			if (!UserAccount->AuthToken.AccessToken.IsEmpty() && UserAccount->AuthToken.AuthState != EAuthTokenState::AuthFailed)
			{
				return ELoginStatus::LoggedIn;
			}
		}
	}
	return ELoginStatus::NotLoggedIn;
}

FString FOnlineIdentityMcp::GetPlayerNickname(int32 LocalUserNum) const
{
	const TSharedPtr<const FUniqueNetId> UserId = GetUniquePlayerId(LocalUserNum);
	if (UserId.IsValid())
	{
		return GetPlayerNickname(*UserId);
	}
	return TEXT("InvalidMCPUser");
}

FString FOnlineIdentityMcp::GetPlayerNickname(const FUniqueNetId& UserId) const
{
	const TSharedRef<FUserOnlineAccountMcp>* UserAccountPtr = UserAccounts.Find(UserId.ToString());
	if (UserAccountPtr)
	{
		return (*UserAccountPtr)->GetDisplayName();
	}
	return TEXT("InvalidMCPUser");
}

FString FOnlineIdentityMcp::GetAuthToken(int32 LocalUserNum) const
{
	if (McpSubsystem->IsDedicated())
	{
		if (LocalUserNum > 0) UE_LOG_ONLINE(Warning, TEXT("FOnlineIdentityMcp::GetAuthToken: LocalUserNum is %i instead of 0 on dedicated server."), LocalUserNum);
		const FString ClientId = McpSubsystem->GetClientId();
		return GetClientAuthTokenStr(ClientId);
	}
	else
	{
		const TSharedPtr<const FUniqueNetId> UserId = GetUniquePlayerId(LocalUserNum);
		if (!UserId.IsValid()) return FString();

		const TSharedPtr<FUserOnlineAccount> UserAccount = GetUserAccount(*UserId);
		if (!UserAccount.IsValid()) return FString();

		return UserAccount->GetAccessToken();
	}
}

void FOnlineIdentityMcp::GetUserPrivilege(const FUniqueNetId& UserId, EUserPrivileges::Type Privilege, const FOnGetUserPrivilegeCompleteDelegate& Delegate)
{
	if (Privilege != EUserPrivileges::CanPlayOnline)
	{
		Delegate.ExecuteIfBound(UserId, Privilege, (uint32)EPrivilegeResults::NoFailures);
		return;
	}

	FString ErrorStr;
	bool bSuccess = false;

	// Check if we have pending privilege request for this user
	bool bHasPendingRequest = false;
	for (const TPair<TWeakPtr<IHttpRequest>, FPendingUserPrivilege>& PendingRequest : UserPrivilegeRequests)
	{
		if (PendingRequest.Value.UserId == UserId)
		{
			bHasPendingRequest = true;
			break;
		}
	}

	if (bHasPendingRequest)
	{
		ErrorStr = FString::Printf(TEXT("Already pending privilege request for user=%s"), *UserId.ToString());
	}
	else if (!McpSubsystem->GetMcpGameService().IsValid())
	{
		ErrorStr = TEXT("Game Service Not Configured");
	}
	else
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserPrivilegeRequests.Add(HttpRequest, {FUniqueNetIdString(UserId)});

		const FString PlatformName = FPlatformProperties::IniPlatformName();
		const FString BuildVersion = FApp::GetBuildVersion();
		const FString BuildVersionWithMcpPlatform = PlatformName + "-" + BuildVersion;
		const FString RequestURL = GetBaseUrl() + QueryBuildVersionUrl.Replace(TEXT("`ver"), *FGenericPlatformHttp::UrlEncode(BuildVersionWithMcpPlatform));

		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::UserPrivilege_HttpRequestComplete, EUserPrivileges::CanPlayOnline, Delegate);
		HttpRequest->SetURL(RequestURL);
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
		HttpRequest->SetVerb(TEXT("GET"));

		if (McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest, ErrorStr))
		{
			UE_LOG_ONLINE(Verbose, TEXT("ending User Privilege request. url=%s"), *RequestURL);
			bSuccess = true;
		}
	}

	if (!bSuccess)
	{
		UE_LOG_ONLINE(Warning, TEXT("GetUserPrivilege failed. %s"), *ErrorStr);
		Delegate.ExecuteIfBound(UserId, EUserPrivileges::CanPlayOnline, (uint32)EPrivilegeResults::GenericFailure);
	}
}

FPlatformUserId FOnlineIdentityMcp::GetPlatformUserIdFromUniqueNetId(const FUniqueNetId& UniqueNetId)
{
	for (int i = 0; i < MAX_LOCAL_PLAYERS; ++i)
	{
		auto CurrentUniqueId = GetUniquePlayerId(i);
		if (CurrentUniqueId.IsValid() && (*CurrentUniqueId == UniqueNetId))
		{
			return i;
		}
	}

	return PLATFORMUSERID_NONE;
}

FString FOnlineIdentityMcp::GetAuthType() const
{
	return FString();
}

bool FOnlineIdentityMcp::RefreshAuth(FAuthTokenMcp& AuthToken)
{
	if (AuthToken.AuthState == EAuthTokenState::AuthVerify_InProgress && AuthToken.AuthState == EAuthTokenState::AuthRefresh_InProgress)
	{
		UE_LOG_ONLINE(Warning, TEXT("RefreshAuth already in progress."));
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	if (AuthToken.AuthType == EAuthTokenType::AuthUser) UserTokenRequests.Add(HttpRequest, {AuthToken});
	else ClientTokenRequests.Add(HttpRequest, {AuthToken});

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::RefreshAuth_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + GrantTokenUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), *GetBasicAuth(AuthToken.ClientId));
	HttpRequest->SetVerb(TEXT("POST"));
	SetCommonRequestHeaders(HttpRequest);

	FString GrantPayload;
	if (AuthToken.AuthType == EAuthTokenType::AuthUser) GrantPayload = TEXT("grant_type=refresh_token&refresh_token=") + AuthToken.RefreshToken;
	else GrantPayload = TEXT("grant_type=client_credentials");

	HttpRequest->SetContentAsString(GrantPayload);

	UE_LOG_ONLINE(Verbose, TEXT("RefreshAuth request. url=%s, id=%s, Payload=%s"), *HttpRequest->GetURL(), *AuthToken.AccountId, *GrantPayload);

	AuthToken.AuthState = EAuthTokenState::AuthRefresh_InProgress;
	AuthToken.bRefreshRetryPending = false;
	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::AuthClient(const FString& ClientId)
{
	for (const TPair<TWeakPtr<IHttpRequest>, FPendingAuthClient>& ExistingRequest : ClientAuthRequests)
	{
		if (ExistingRequest.Value.ClientId == ClientId)
		{
			const FString ErrorStr = FString::Printf(TEXT("Already pending auth for client=%s"), *ClientId);
			TriggerOnAuthClientCompleteDelegates(ErrorStr.IsEmpty(), ClientId, TEXT("Client auth already in progress."));
			return false;
		}
	}

	TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	ClientAuthRequests.Add(HttpRequest, {ClientId});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::ClientAuth_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + GrantTokenUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), *GetBasicAuth(ClientId));
	HttpRequest->SetVerb(TEXT("POST"));

	if (!ClientAuths.Contains(ClientId))
	{
		ClientAuths.Add(ClientId, MakeShared<FClientOnlineAuth>());;
	}
	TSharedRef<FClientOnlineAuth> ClientAuth = ClientAuths.FindRef(ClientId);

	ClientAuth->AuthToken.AuthState = EAuthTokenState::AuthInProgress;

	const FString GrantPayload = TEXT("grant_type=client_credentials");
	HttpRequest->SetContentAsString(GrantPayload);
	UE_LOG_ONLINE(Verbose, TEXT("Sending Client Auth request. url=%s, Payload=%s"), *HttpRequest->GetURL(), *McpSubsystem->FilterResponseStr(GrantPayload));

	return HttpRequest->ProcessRequest();
}

void FOnlineIdentityMcp::Tick(float DeltaTime)
{
	for (const auto Pair : UserAccounts)
	{
		TSharedRef<FUserOnlineAccountMcp> UserAccount = Pair.Value;
		if (UserAccount->AuthToken.bRefreshRetryPending)
		{
			UserAccount->AuthToken.RefreshRetryCountdown -= DeltaTime;
			if (UserAccount->AuthToken.RefreshRetryCountdown <= 0.0f)
			{
				RefreshAuth(UserAccount->AuthToken);
			}
		}
		else
		{
			if (UserAccount->AuthToken.AuthState == EAuthTokenState::AuthValid || UserAccount->AuthToken.AuthState == EAuthTokenState::AuthVerify_InProgress || UserAccount->AuthToken.AuthState == EAuthTokenState::AuthRefresh_InProgress)
			{
				UserAccount->AuthToken.AccessExpires -= DeltaTime;
				UserAccount->AuthToken.RefreshExpires -= DeltaTime;
				UserAccount->AuthToken.VerifyCountdown -= DeltaTime;

				if (UserAccount->AuthToken.AuthState == EAuthTokenState::AuthValid)
				{
					if ((UserAccount->AuthToken.AccessToken.IsEmpty() || UserAccount->AuthToken.AccessExpires <= 0.0f) &&
						(UserAccount->AuthToken.RefreshToken.IsEmpty() || UserAccount->AuthToken.RefreshExpires <= 0.0f) ||
						FAuthTokenMcp::RefreshTokenThreshold > UserAccount->AuthToken.AccessExpires)
					{
						RefreshAuth(UserAccount->AuthToken);
					}

					if (UserAccount->AuthToken.VerifyCountdown <= 0.0f)
					{
						VerifyAuth(UserAccount->AuthToken);
					}
				}
			}
		}

		if (UserAccount->AuthTokenPurchase.AuthState == EAuthTokenState::AuthValid)
		{
			UserAccount->AuthTokenPurchase.AccessExpires -= DeltaTime;
			if (UserAccount->AuthTokenPurchase.AccessExpires <= 0.0f)
			{
				UserAccount->AuthTokenPurchase.AccessExpires = 0.0f;
				UserAccount->AuthTokenPurchase.AuthState = EAuthTokenState::AuthNotStarted;

				int32 LocalUserIdx = 0;
				GetLocalUserIdx(*UserAccount->GetUserId(), LocalUserIdx);
				TriggerOnLoginPurchaseCompleteDelegates(LocalUserIdx, false, *UserAccount->GetUserId(), TEXT("Purchase auth expired"));
			}
		}
	}

	for (auto Pair : ClientAuths)
	{
		TSharedRef<FClientOnlineAuth> ClientAuth = Pair.Value;
		if (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthValid || ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthVerify_InProgress || ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthRefresh_InProgress)
		{
			ClientAuth->AuthToken.AccessExpires -= DeltaTime;
			if (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthValid && FAuthTokenMcp::RefreshTokenThreshold > ClientAuth->AuthToken.AccessExpires)
			{
				ClientAuth->AuthToken.AuthState = EAuthTokenState::AuthNotStarted;
			}
		}
	}

	if (XmppReconnectCountdown >= 0.0f)
	{
		XmppReconnectCountdown -= DeltaTime;
		if (XmppReconnectCountdown < 0.0f)
		{
			for (const auto Pair : UserAccounts)
			{
				TSharedRef<FUserOnlineAccountMcp> UserAccount = Pair.Value;
				LoginXmpp(*UserAccount->GetUserId());
			}

			XmppReconnectCountdown = FMath::RandRange(0.5f, 1.5f) * ReconnectXmppRetryTime;
		}
	}
}

bool FOnlineIdentityMcp::IsLocalAuthToken(const FHttpRequestPtr& HttpRequest)
{
	FString AuthHeader = HttpRequest->GetHeader(TEXT("Authorization"));
	if (AuthHeader.IsEmpty()) return false;

	FString Unused;
	FString AuthToken;
	if (!AuthHeader.Split(TEXT(" "), &Unused, &AuthToken)) return false;

	// If the token matches any the received tokens it's not local
	for (const auto Pair : UserAccounts) if (Pair.Value->AuthToken.AccessToken.Equals(AuthToken, ESearchCase::IgnoreCase)) return false;
	for (const auto Pair : ClientAuths) if (Pair.Value->AuthToken.AccessToken.Equals(AuthToken, ESearchCase::IgnoreCase)) return false;

	// If we did not match any it's local
	return true;
}

void FOnlineIdentityMcp::HandleConnectionDenied(const FHttpRequestPtr& HttpRequest, const FHttpResponsePtr& HttpResponse, bool bSucceeded, FMcpQueryResult& McpResult)
{
	DumpAuthTokens();

	const FString AuthHeader = HttpRequest->GetHeader(TEXT("Authorization"));
	if (AuthHeader.IsEmpty()) return;

	FString Unused;
	FString AuthToken;
	if (!AuthHeader.Split(TEXT(" "), &Unused, &AuthToken)) return;

	for (const auto Pair : UserAccounts)
	{
		if (Pair.Value->AuthToken.AccessToken.Equals(AuthToken, ESearchCase::IgnoreCase))
		{
			HandleInvalidAuth(Pair.Value->AuthToken);
		}
	}

	for (const auto Pair : ClientAuths)
	{
		if (Pair.Value->AuthToken.AccessToken.Equals(AuthToken, ESearchCase::IgnoreCase))
		{
			HandleInvalidAuth(Pair.Value->AuthToken);
		}
	}
}

void FOnlineIdentityMcp::HandleInvalidAuth(FAuthTokenMcp& AuthToken)
{
	UE_LOG_ONLINE(Warning, TEXT("Invalid auth token %s"), *GetAuthTokenMcpDebugString(AuthToken));

	if (AuthToken.AuthState == EAuthTokenState::AuthVerify_InProgress || AuthToken.AuthState == EAuthTokenState::AuthRefresh_InProgress)
	{
		UE_LOG_ONLINE(Verbose, TEXT("HandleInvalidAuth ignored, token in state %s"), EAuthTokenState::ToString(AuthToken.AuthState));
		return;
	}

	AuthToken.AuthState = EAuthTokenState::AuthFailed;
	VerifyAuth(AuthToken);
}

void FOnlineIdentityMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineIdentityMcp::HandleXmppConnectionCreated"));

	OnXmppLogingChangedDelegateHandle = Connection->OnLoginChanged().AddThreadSafeSP(this, &FOnlineIdentityMcp::OnXmppLoginChanged);
	OnXmppLogingCompleteDelegateHandle = Connection->OnLoginComplete().AddThreadSafeSP(this, &FOnlineIdentityMcp::OnXmppLoginComplete);
}

void FOnlineIdentityMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineIdentityMcp::HandleXmppConnectionRemoved"));
	Connection->OnLoginChanged().Remove(OnXmppLogingChangedDelegateHandle);
	Connection->OnLoginComplete().Remove(OnXmppLogingCompleteDelegateHandle); // Decomp does not do this, but it makes sense to remove it
}

bool FOnlineIdentityMcp::GetLocalUserIdx(const FUniqueNetId& UserId, int32& OutLocalUserIdx) const
{
	for (auto Pair : UserIds)
	{
		if (*Pair.Value == UserId)
		{
			OutLocalUserIdx = Pair.Key;
			return true;
		}
	}
	return false;
}

int FOnlineIdentityMcp::GetLocalUserIdx(const FUniqueNetId& UserId) const
{
	int Result = 0;
	GetLocalUserIdx(UserId, Result);
	return Result;
}

TSharedPtr<FClientOnlineAuth> FOnlineIdentityMcp::GetClientAuthTokenMcp(const FString& ClientId) const
{
	if (!ClientAuths.Contains(ClientId))
	{
		UE_LOG_ONLINE(Verbose, TEXT("No valid auth for clientId=%s"), *ClientId);
		return nullptr;
	}
	return ClientAuths.FindRef(ClientId);
}

FString FOnlineIdentityMcp::GetClientAuthTokenStr(const FString& ClientId) const
{
	const TSharedRef<FClientOnlineAuth>* ExistingAuth = ClientAuths.Find(ClientId);
	if (!ExistingAuth)
	{
		UE_LOG_ONLINE(Verbose, TEXT("No valid auth for clientId=%s"), *ClientId);
		return FString();
	}

	return (*ExistingAuth)->AuthToken.AccessToken;
}

void FOnlineIdentityMcp::GetExternalAuths(const FUniqueNetId& LocalUserId, const FString& Type, TArray<FAuthExternalMcp>& OutExternalAuths) const
{
	const TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(LocalUserId.ToString());
	if (!UserAccount) return;

	for (const FAuthExternalMcp& ExternalAuth : (*UserAccount)->ExternalAuths)
	{
		if (ExternalAuth.Type.Equals(Type, ESearchCase::IgnoreCase))
		{
			OutExternalAuths.Add(ExternalAuth);
		}
	}
}

TSharedPtr<FUserOnlineAccountMcp> FOnlineIdentityMcp::GetUserAccountMcp(const FUniqueNetId& UserId) const
{
	if (!UserAccounts.Contains(UserId.ToString())) return nullptr;
	return *UserAccounts.Find(UserId.ToString());
}

void FOnlineIdentityMcp::OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginState)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineIdentityMcp::OnXmppLoginChanged %s %s"), *UserJid.GetFullPath(), LoginState == EXmppLoginStatus::LoggedIn ? TEXT("loggedin") : TEXT("loggedout"));

	switch (LoginState)
	{
	case EXmppLoginStatus::LoggedIn:
		XmppReconnectCountdown = -1.0f;
		return;
	case EXmppLoginStatus::LoggedOut:
		if (!bShouldBeLoggedInToXmpp) XmppReconnectCountdown = -1.0f;
		else if (bShouldReconnectXmpp) XmppReconnectCountdown = 0.0f;
	default:
		return;
	}
}

void FOnlineIdentityMcp::OnXmppLoginComplete(const FXmppUserJid& UserJid, bool bWasSuccessful, const FString& Error)
{
	FPendingLoginStatus* PendingLoginStatus = PendingLoginStatusMap.Find(UserJid.Id);
	if (PendingLoginStatus)
	{
		FPendingLoginStatus::FPendingLoginElement Status;
		Status.bSuccess = bWasSuccessful;
		Status.ErrorStr = Error;
		Status.bFinished = true;
		PendingLoginStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::XMPP, Status);
	}
	FinalizeAsyncLoginTasks(FUniqueNetIdString(UserJid.Id));
}

bool FOnlineIdentityMcp::KillAuthSessionById(const FAuthTokenMcp& AuthToken)
{
	if (AuthToken.AccessToken.IsEmpty() || AuthToken.AccessExpires <= 0.0) return false;

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	const FString RequestURL = GetBaseUrl() + KillSessionsUrl + TEXT("/") + AuthToken.AccessToken;
	HttpRequest->SetURL(RequestURL);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AuthToken.AccessToken);
	HttpRequest->SetVerb(TEXT("DELETE"));
	UE_LOG_ONLINE(VeryVerbose, TEXT("KillAuthSessions request. url=%s, id=%s"), *HttpRequest->GetURL(), *AuthToken.AccountId);
	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::KillAuthSessions(const FAuthTokenMcp& AuthToken, EAuthTokenKillType::Type KillType)
{
	if (AuthToken.AccessToken.IsEmpty() || AuthToken.AccessExpires <= 0.0) return false;

	FString KillTypeStr;
	switch (KillType)
	{
	case EAuthTokenKillType::AuthKill_All:
		KillTypeStr = TEXT("ALL");
		break;
	case EAuthTokenKillType::AuthKill_Others:
		KillTypeStr = TEXT("OTHERS");
		break;
	case EAuthTokenKillType::AuthKill_AllAccountClient:
		KillTypeStr = TEXT("ALL_ACCOUNT_CLIENT");
		break;
	case EAuthTokenKillType::AuthKill_OthersAccountClient:
		KillTypeStr = TEXT("OTHERS_ACCOUNT_CLIENT");
		break;
	case EAuthTokenKillType::AuthKill_OthersAccountClientService:
		KillTypeStr = TEXT("OTHERS_ACCOUNT_CLIENT_SERVICE");
		break;
	default:
		KillTypeStr = "";
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::KillAuthSessions_HttpRequestComplete);
	const FString RequestURL = GetBaseUrl() + KillSessionsUrl + TEXT("?killType=") + KillTypeStr;
	HttpRequest->SetURL(RequestURL);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AuthToken.AccessToken);
	HttpRequest->SetVerb(TEXT("DELETE"));

	UE_LOG_ONLINE(VeryVerbose, TEXT("KillAuthSessions request. url=%s, id=%s"), *HttpRequest->GetURL(), *AuthToken.AccountId);

	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::VerifyAuth(FAuthTokenMcp& AuthToken)
{
	if (AuthToken.AccessToken.IsEmpty() || AuthToken.AccessExpires <= 0.0)
	{
		TriggerOnVerifyAuthCompleteDelegates(false, AuthToken, FAuthTokenVerifyMcp(), TEXT("VerifyAuth failed. No valid access token."));
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	UserTokenRequests.Add(HttpRequest, {AuthToken});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::VerifyAuth_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + VerifyTokenUrl + TEXT("?includePerms=true"));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AuthToken.AccessToken);
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("VerifyAuth request. url=%s, %s id=%s, state=%d, accessexpires=%0.2f"), *HttpRequest->GetURL(), *GetAuthTokenMcpDebugString(AuthToken), *AuthToken.AccountId, (int)AuthToken.AuthState, AuthToken.AccessExpires);

	AuthToken.AuthState = EAuthTokenState::AuthVerify_InProgress;
	return HttpRequest->ProcessRequest();
}


void FOnlineIdentityMcp::AddExternalAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("FOnlineIdentityMcp.AddExternalAuth"));

	FString ErrorStr;
	FPendingExternalAuthOp PendingOp = ExternalAuthRequests.FindAndRemoveChecked(HttpRequest);
	FAuthExternalMcp ExternalAuthEntry;

	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("AddExternalAuth request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (ExternalAuthEntry.FromJson(ResponseStr))
		{
			TSharedRef<FUserOnlineAccountMcp>* OnlineAccount = UserAccounts.Find(PendingOp.UserId.ToString());
			if (OnlineAccount)
			{
				(*OnlineAccount)->ExternalAuths.Add(ExternalAuthEntry);
				return;
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty()) UE_LOG_ONLINE(Warning, TEXT("AddExternalAuth request failed. %s"), *ErrorStr);
	TriggerOnAddExternalAuthCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.UserId, ExternalAuthEntry, ErrorStr);
}

static void UpdateExpirationTimes(const FString& ServerTime, FAuthTokenMcp& AuthTokenMcp)
{
	FDateTime UTCNow = FDateTime::UtcNow();
	if (ServerTime.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("No date in response header, using local calculation"));
	}
	if (!FDateTime::ParseHttpDate(ServerTime, UTCNow))
	{
		UE_LOG_ONLINE(Warning, TEXT("Failed to parse response UTC time, using local calculation"));
	}

	const double OldAccessExpires = AuthTokenMcp.AccessExpires;
	AuthTokenMcp.AccessExpires = (AuthTokenMcp.AccessExpiresUTC - UTCNow).GetTotalSeconds();
	AuthTokenMcp.RefreshExpires = (AuthTokenMcp.RefreshExpiresUTC - UTCNow).GetTotalSeconds();

	if (OldAccessExpires <= 0.0)
	{
		UE_LOG_ONLINE(Verbose, *GetAuthTokenMcpDebugString(AuthTokenMcp));
	}
	else
	{
		UE_LOG_ONLINE(Verbose, TEXT("%s drift: %0.2f"), *GetAuthTokenMcpDebugString(AuthTokenMcp), AuthTokenMcp.AccessExpires - OldAccessExpires);
	}
}

static void UpdateExpirationTimes(const FString& ServerTime, FAuthTokenVerifyMcp& AuthTokenMcp, double LastExpiresTime)
{
	FDateTime UTCNow = FDateTime::UtcNow();
	if (ServerTime.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("No date in response header, using local calculation"));
	}
	if (!FDateTime::ParseHttpDate(ServerTime, UTCNow))
	{
		UE_LOG_ONLINE(Warning, TEXT("Failed to parse response UTC time, using local calculation"));
	}

	AuthTokenMcp.TokenExpires = (AuthTokenMcp.AccessExpiresUTC - UTCNow).GetTotalSeconds();

	static int UpdateCount = 0;
	if (UpdateCount % 20 == 0)
	{
		UE_LOG_ONLINE(Verbose, TEXT("%s drift: %0.2f"), *GetAuthTokenVerifyMcpDebugString(AuthTokenMcp), AuthTokenMcp.TokenExpires - LastExpiresTime);
	}
	UpdateCount++;
}

void FOnlineIdentityMcp::ClientAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.ClientAuth"));

	const FPendingAuthClient PendingOp = ClientAuthRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		const FString LogMessage = FString::Printf(TEXT("Client auth request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (HttpResponse->GetResponseCode() == 200)
			UE_LOG_ONLINE(Verbose, TEXT("%s"), *LogMessage)
		else
			UE_LOG_ONLINE(Warning, TEXT("%s"), *LogMessage);

		FAuthTokenMcp AuthTokenMcp;
		AuthTokenMcp.AuthType = EAuthTokenType::AuthClient;
		AuthTokenMcp.AuthState = EAuthTokenState::AuthFailed;

		if (AuthTokenMcp.FromJson(ResponseStr))
		{
			if (!AuthTokenMcp.AccessToken.IsEmpty())
			{
				const FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
				UpdateExpirationTimes(ServerDate, AuthTokenMcp);

				if (!ClientAuths.Contains(PendingOp.ClientId))
				{
					ClientAuths.Add(PendingOp.ClientId, MakeShared<FClientOnlineAuth>());;
				}

				const TSharedRef<FClientOnlineAuth> ClientAuth = ClientAuths.FindRef(PendingOp.ClientId);
				AuthTokenMcp.AuthState = EAuthTokenState::AuthValid;
				ClientAuth->AuthToken = AuthTokenMcp;
				return;
			}
			else
			{
				ErrorStr = TEXT("No auth token");
			}
		}
		else
		{
			ErrorStr = TEXT("Invalid response payload");
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty()) UE_LOG_ONLINE(Warning, TEXT("Client auth request failed. %s"), *ErrorStr);
	TriggerOnAuthClientCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.ClientId, ErrorStr);
}

void FOnlineIdentityMcp::CreateAccount_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.CreateAccount"));

	FPendingCreateAccount PendingOp = CreateAccountRequests.FindAndRemoveChecked(HttpRequest);

	FCreateAccountResultMcp AccountResult;
	FOnlineAccountCredentials AccountCredentials;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("CreateAccount request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (AccountResult.FromJson(ResponseStr))
		{
			AccountCredentials.Type = TEXT("internal");
			AccountCredentials.Id = AccountResult.AccountInfo.Id;
			AccountCredentials.Token = AccountResult.InternalAuthKey;

			// Could probably just be "Add" since we're creating a new account
			if (!UserAccounts.Contains(AccountResult.AccountInfo.Id))
			{
				UserAccounts.Add(AccountResult.AccountInfo.Id, MakeShared<FUserOnlineAccountMcp>(AccountResult.AccountInfo.Id));
			}
			TSharedRef<FUserOnlineAccountMcp> AccountMcp = UserAccounts.FindRef(AccountResult.AccountInfo.Id);

			AccountMcp->bHeadless = AccountResult.AccountInfo.bHeadless;
			AccountMcp->AuthToken = AccountResult.AuthToken;
			AccountMcp->AccountCredentials = AccountCredentials;

			UserIds.Add(PendingOp.LocalUserNum, AccountMcp->GetUserId());
			return;
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("CreateAccount request failed. %s"), *ErrorStr);
	}

	TriggerOnCreateAccountCompleteDelegates(ErrorStr.IsEmpty(), FUniqueNetIdString(AccountResult.AccountInfo.Id), AccountCredentials, ErrorStr);
}

void FOnlineIdentityMcp::GenerateExchangeCode_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.GenerateExchangeCode"));

	FPendingExchangeCodeOp PendingOp = ExchangeTokenRequests.FindAndRemoveChecked(HttpRequest);

	FAuthTokenExchangeCodeMcp ExchangeCode;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Generate exchange code request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (!ExchangeCode.FromJson(ResponseStr))
		{
			ErrorStr = TEXT("Invalid response payload");
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Generate exchange code request failed. %s"), *ErrorStr);
	}

	if (PendingOp.DestUrl.IsEmpty())
	{
		TriggerOnGenerateExchangeCodeCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.UserId, ExchangeCode, ErrorStr);
	}
	else if (!ErrorStr.IsEmpty())
	{
		FString RedirectUrl = GetRedirectUrl();
		if (RedirectUrl.IsEmpty())
		{
			UE_LOG_ONLINE(Warning, TEXT("Unable to get RedirectUrl"));
			PendingOp.Delegate.ExecuteIfBound(false, PendingOp.UserId, PendingOp.DestUrl);
		}
		else
		{
			FString FinalUrl = ExchangeRedirectUrl.Replace(TEXT("`code"), *ExchangeCode.AccessCode).Replace(TEXT("`desturl"), *FGenericPlatformHttp::UrlEncode(PendingOp.DestUrl));
			PendingOp.Delegate.ExecuteIfBound(true, PendingOp.UserId, FinalUrl);
		}
	}
	else
	{
		PendingOp.Delegate.ExecuteIfBound(false, PendingOp.UserId, PendingOp.DestUrl);
	}
}

void FOnlineIdentityMcp::KillAuthSessions_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.KillAuthSessions"));

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Kill auth sessions request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));
		return;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Kill auth sessions request failed. %s"), *ErrorStr);
	}
}

void FOnlineIdentityMcp::Login_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.Login"));

	const FPendingAuthUser PendingOp = UserAuthRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;

	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Login request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		FAuthTokenMcp AuthTokenMcp;
		if (!AuthTokenMcp.FromJson(ResponseStr))
		{
			ErrorStr = TEXT("Invalid response payload");
		}
		else if (AuthTokenMcp.AccountId.IsEmpty())
		{
			ErrorStr = TEXT("No user id");
		}
		else if (AuthTokenMcp.AccessToken.IsEmpty())
		{
			ErrorStr = TEXT("No auth token");
		}
		else
		{
			if (!UserAccounts.Contains(AuthTokenMcp.AccountId))
			{
				UserAccounts.Add(AuthTokenMcp.AccountId, MakeShared<FUserOnlineAccountMcp>(AuthTokenMcp.AccountId));
			}
			TSharedRef<FUserOnlineAccountMcp> UserAccount = UserAccounts.FindRef(AuthTokenMcp.AccountId);

			UserAccount->AuthToken = AuthTokenMcp;

			const FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
			UpdateExpirationTimes(ServerDate, UserAccount->AuthToken);

			UserIds.Add(PendingOp.LocalUserNum, UserAccount->GetUserId());

			if (!bAllowMultiLogin) KillAuthSessions(UserAccount->AuthToken, EAuthTokenKillType::AuthKill_OthersAccountClientService);

			StartAsyncLoginTasks(PendingOp.LocalUserNum, *UserAccount->GetUserId());
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		if (!ErrorStr.StartsWith(TEXT("errormessage="), ESearchCase::IgnoreCase))
		{
			ErrorStr = TEXT("errormessage=") + ErrorStr;
		}
		if (!ErrorStr.Contains(TEXT("errorcode="), ESearchCase::IgnoreCase))
		{
			ErrorStr += FString::Printf(TEXT(" errorcode=%d"), McpResult.NumericErrorCode);
		}

		UE_LOG_ONLINE(Warning, TEXT("Login request failed. %s"), *ErrorStr);
		TriggerOnLoginCompleteDelegates(PendingOp.LocalUserNum, ErrorStr.IsEmpty(), FUniqueNetIdString(), ErrorStr);
		TriggerOnLoginPurchaseCompleteDelegates(PendingOp.LocalUserNum, false, FUniqueNetIdString(), ErrorStr);
	}
}

void FOnlineIdentityMcp::LoginPurchase_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.LoginPurchase"));

	const FPendingAuthUser PendingOp = UserAuthRequests.FindAndRemoveChecked(HttpRequest);

	FAuthTokenMcp AuthTokenMcp;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Login (for purchase) request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (!AuthTokenMcp.FromJson(ResponseStr))
		{
			ErrorStr = TEXT("Invalid response payload");
		}
		else if (AuthTokenMcp.AccountId.IsEmpty())
		{
			ErrorStr = TEXT("No user id");
		}
		else if (AuthTokenMcp.AccessToken.IsEmpty())
		{
			ErrorStr = TEXT("No auth token");
		}
		else
		{
			TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(AuthTokenMcp.AccountId);
			if (UserAccount)
			{
				(*UserAccount)->AuthTokenPurchase = AuthTokenMcp;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("No user account entry found for id=%s"), *AuthTokenMcp.AccountId);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Login (for purchase) request failed. %s"), *ErrorStr);
	}
	TriggerOnLoginPurchaseCompleteDelegates(PendingOp.LocalUserNum, ErrorStr.IsEmpty(), FUniqueNetIdString(AuthTokenMcp.AccountId), ErrorStr);
}

void FOnlineIdentityMcp::PostLoggedInUserMetaData_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.PostLoggedInUserMetaData"));

	const FPendingPostUserMetaDataOp PendingOp = UserPostMetaDataRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("PostLoggedInUserMetaData request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(PendingOp.UserId.ToString());
		if (UserAccount)
		{
			(*UserAccount)->AccountData.FindOrAdd(PendingOp.AttrName) = PendingOp.AttrValue;
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}


	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("PostLoggedInUserMetaData request failed. %s"), *ErrorStr);
	}
}

void FOnlineIdentityMcp::QueryAuthSessions_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.QueryAuthSessions"));

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Query auth sessions request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("Query auth sessions request failed. %s"), *ErrorStr);
	}
}

void FOnlineIdentityMcp::RefreshAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.RefreshAuth"));

	FPendingToken PendingOp;
	if (UserTokenRequests.Contains(HttpRequest))
	{
		PendingOp = UserTokenRequests.FindAndRemoveChecked(HttpRequest);
	}
	else
	{
		PendingOp = ClientTokenRequests.FindAndRemoveChecked(HttpRequest);
	}

	FAuthTokenMcp AuthTokenMcp;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Refresh auth request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (!AuthTokenMcp.FromJson(ResponseStr))
		{
			ErrorStr = TEXT("Invalid response payload");
		}
		else if (PendingOp.AuthToken.AuthType == EAuthTokenType::AuthUser && AuthTokenMcp.AccountId.IsEmpty())
		{
			ErrorStr = TEXT("No user id");
		}
		else if (AuthTokenMcp.AccessToken.IsEmpty())
		{
			ErrorStr = TEXT("No auth token");
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	bool bAuthValid = ErrorStr.IsEmpty();
	if (!bAuthValid)
	{
		UE_LOG_ONLINE(Warning, TEXT("Refresh auth request failed. %s"), *ErrorStr);
	}

	if (HttpResponse.IsValid())
	{
		if (PendingOp.AuthToken.AuthType == EAuthTokenType::AuthUser)
		{
			TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(AuthTokenMcp.AccountId);
			if (UserAccount)
			{
				EAuthTokenState::Type PreviousState = (*UserAccount)->AuthToken.AuthState;
				(*UserAccount)->AuthToken = AuthTokenMcp;
				(*UserAccount)->AuthToken.AuthType = EAuthTokenType::AuthUser;
				(*UserAccount)->AuthToken.AuthState = bAuthValid ? EAuthTokenState::AuthValid : EAuthTokenState::AuthFailed;
				(*UserAccount)->AuthToken.RefreshRetryAttempts = 0;

				if (bAuthValid)
				{
					const FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
					UpdateExpirationTimes(ServerDate, (*UserAccount)->AuthToken);
				}

				if ((*UserAccount)->AuthToken.AuthState == EAuthTokenState::AuthFailed)
				{
					int LocalUserIdx = 0;
					GetLocalUserIdx((*UserAccount)->GetUserId().Get(), LocalUserIdx);
					LogoutInternal(LocalUserIdx, TEXT("Auth no longer valid"));
				}

				if (PreviousState == EAuthTokenState::AuthRefresh_InProgress && (*UserAccount)->AuthToken.AuthState == EAuthTokenState::AuthValid)
				{
					TryPendingXmppConnectionNow();
				}
			}
		}
		else
		{
			TSharedRef<FClientOnlineAuth>* ClientAuth = ClientAuths.Find(PendingOp.AuthToken.ClientId);
			if (ClientAuth)
			{
				(*ClientAuth)->AuthToken = AuthTokenMcp;
				(*ClientAuth)->AuthToken.AuthType = EAuthTokenType::AuthClient;
				(*ClientAuth)->AuthToken.AuthState = bAuthValid ? EAuthTokenState::AuthValid : EAuthTokenState::AuthFailed;

				if (bAuthValid)
				{
					const FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
					UpdateExpirationTimes(ServerDate, (*ClientAuth)->AuthToken);
				}
			}
		}
	}
	else if (PendingOp.AuthToken.AuthType == EAuthTokenType::AuthUser)
	{
		TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(AuthTokenMcp.AccountId);
		if (UserAccount)
		{
			if (
				!(*UserAccount)->AuthToken.HasValidRefreshToken() ||
				FAuthTokenMcp::RefreshTokenRetryInterval <= 0.0f ||
				(FAuthTokenMcp::RefreshTokenMaxRetries > 0 && (*UserAccount)->AuthToken.RefreshRetryAttempts >= FAuthTokenMcp::RefreshTokenMaxRetries)
			)
			{
				int LocalUserIdx = 0;
				GetLocalUserIdx((*UserAccount)->GetUserId().Get(), LocalUserIdx);
				LogoutInternal(LocalUserIdx, TEXT("Auth no longer valid"));
			}
			else
			{
				(*UserAccount)->AuthToken.bRefreshRetryPending = true;
				(*UserAccount)->AuthToken.RefreshRetryAttempts++;
				(*UserAccount)->AuthToken.RefreshRetryCountdown = FAuthTokenMcp::RefreshTokenRetryInterval;
			}
		}
	}

	TriggerOnRefreshAuthCompleteDelegates(bAuthValid, PendingOp.AuthToken, AuthTokenMcp, ErrorStr);
}

void FOnlineIdentityMcp::RemoveExternalAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.RemoveExternalAuth"));

	FPendingExternalAuthOp PendingOp = ExternalAuthRequests.FindAndRemoveChecked(HttpRequest);

	FAuthExternalMcp ExternalAuthEntry;

	FString ErrorStr;;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("RemoveExternalAuth request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (UserAccounts.Contains(PendingOp.UserId.ToString()))
		{
			const TSharedRef<FUserOnlineAccountMcp>& UserAccount = UserAccounts[PendingOp.UserId.ToString()];

			int32 Index = UserAccount->ExternalAuths.IndexOfByPredicate([PendingOp](const FAuthExternalMcp& Entry)
			{
				return Entry.Type == PendingOp.AuthExternalRequest.Type;
			});

			if (Index != INDEX_NONE)
			{
				ExternalAuthEntry = UserAccount->ExternalAuths[Index];
				UserAccount->ExternalAuths.RemoveAt(Index);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RemoveExternalAuth request failed. %s"), *ErrorStr);
	}
	TriggerOnRemoveExternalAuthCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.UserId, ExternalAuthEntry, ErrorStr);
}

void FOnlineIdentityMcp::UserPrivilege_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, EUserPrivileges::Type Privilege, FOnGetUserPrivilegeCompleteDelegate Delegate)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.CanPlayOnline"));

	FPendingUserPrivilege PendingOp = UserPrivilegeRequests.FindAndRemoveChecked(HttpRequest);

	EPrivilegeResults Result = EPrivilegeResults::GenericFailure;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("GetUserPrivilege request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TSharedPtr<FJsonObject> JsonMetaData;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonMetaData) || !JsonMetaData.IsValid())
		{
			if (Privilege == EUserPrivileges::CanPlayOnline)
			{
				TSharedPtr<FJsonValue> Type = JsonMetaData->TryGetField(TEXT("type"));
				if (Type.IsValid())
				{
					FString TypeStr;
					if (Type->TryGetString(TypeStr))
					{
						if (TypeStr == TEXT("NO_UPDATE"))
						{
							Result = EPrivilegeResults::NoFailures;
						}
						else if (TypeStr == TEXT("NOT_ENABLED") || TypeStr == TEXT("SOFT_UPDATE") || TypeStr == TEXT("HARD_UPDATE"))
						{
							Result = EPrivilegeResults::RequiredPatchAvailable;
						}
					}
					else
					{
						ErrorStr = FString::Printf(TEXT("Payload field of wrong type=%s"), *ResponseStr);
					}
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Payload missing required field=%s"), TEXT("type"));
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RemoveExternalAuth request failed. %s"), *ErrorStr);
	}
	Delegate.ExecuteIfBound(PendingOp.UserId, Privilege, (uint32)Result);
}

void FOnlineIdentityMcp::VerifyAuth_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.VerifyAuth"));

	FPendingToken PendingOp = UserTokenRequests.FindAndRemoveChecked(HttpRequest);

	FAuthTokenVerifyMcp AuthTokenVerifyMcp;

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("Verify auth request complete. url=%s code=%d"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode());
		UE_LOG_ONLINE(VeryVerbose, TEXT("Verify auth request complete. response=%s"), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		if (!AuthTokenVerifyMcp.FromJson(ResponseStr))
		{
			ErrorStr = TEXT("Invalid response payload");
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("VerifyAuth request failed. %s"), *ErrorStr);
	}

	const bool bVerifyFailed = (McpResult.HttpResult == 401 || McpResult.HttpResult == 403) && McpResult.ErrorCode.StartsWith(TEXT("errors.com.epicgames."), ESearchCase::IgnoreCase);

	if (PendingOp.AuthToken.AuthType == EAuthTokenType::AuthUser)
	{
		if (UserAccounts.Contains(PendingOp.AuthToken.AccountId))
		{
			const TSharedRef<FUserOnlineAccountMcp>& UserAccount = UserAccounts[PendingOp.AuthToken.AccountId];

			UserAccount->AuthToken.VerifyCountdown = FAuthTokenMcp::VerifyTokenInterval;
			UserAccount->AuthToken.AuthType = EAuthTokenType::AuthUser;

			if (ErrorStr.IsEmpty())
			{
				FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
				UpdateExpirationTimes(ServerDate, AuthTokenVerifyMcp, UserAccount->AuthToken.AccessExpires);
				UserAccount->AuthTokenVerify = AuthTokenVerifyMcp;
				UserAccount->AuthToken.AccessExpires = FMath::Min(UserAccount->AuthToken.AccessExpires, AuthTokenVerifyMcp.TokenExpires);
				UserAccount->AuthToken.AuthState = EAuthTokenState::AuthValid;
				UserAccount->AuthToken.Perms = AuthTokenVerifyMcp.Perms;
				TriggerOnAuthPermissionsUpdateDelegates(UserAccount);
			}
			else if (bVerifyFailed)
			{
				UserAccount->AuthToken.AuthState = EAuthTokenState::AuthFailed;
				RefreshAuth(UserAccount->AuthToken);
			}
			else
			{
				UE_LOG_ONLINE(Verbose, TEXT("Verify auth response unresolved for user %s, setting to valid but not updating expires time"), *UserAccount->GetUserId()->ToString());
				UserAccount->AuthToken.AuthState = EAuthTokenState::AuthValid;
			}
		}
	}
	else
	{
		if (ClientAuths.Contains(PendingOp.AuthToken.ClientId))
		{
			const TSharedRef<FClientOnlineAuth>& ClientAuth = ClientAuths[PendingOp.AuthToken.ClientId];

			ClientAuth->AuthToken.VerifyCountdown = FAuthTokenMcp::VerifyTokenInterval;
			ClientAuth->AuthToken.AuthType = EAuthTokenType::AuthClient;

			if (ErrorStr.IsEmpty())
			{
				FString ServerDate = HttpResponse->GetHeader(TEXT("Date"));
				UpdateExpirationTimes(ServerDate, AuthTokenVerifyMcp, ClientAuth->AuthToken.AccessExpires);
				ClientAuth->AuthTokenVerify = AuthTokenVerifyMcp;
				ClientAuth->AuthToken.AccessExpires = FMath::Min(ClientAuth->AuthToken.AccessExpires, AuthTokenVerifyMcp.TokenExpires);
				ClientAuth->AuthToken.AuthState = EAuthTokenState::AuthValid;
			}
			else if (bVerifyFailed)
			{
				ClientAuth->AuthToken.AuthState = EAuthTokenState::AuthFailed;
			}
			else
			{
				UE_LOG_ONLINE(Verbose, TEXT("Verify auth response unresolved for client %s, setting to valid but not updating expires time"), *ClientAuth->AuthToken.ClientId);
				ClientAuth->AuthToken.AuthState = EAuthTokenState::AuthValid;
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Verify auth response ignored, can't find ClientAuth for %s"), *PendingOp.AuthToken.ClientId);
		}
	}

	TriggerOnVerifyAuthCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.AuthToken, AuthTokenVerifyMcp, ErrorStr);
}

void FOnlineIdentityMcp::QuerySSODomains_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.QuerySSODomains"));

	FPendingQuerySSODomainsOp PendingOp = QuerySSODomainsRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QuerySSODomains request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TArray<TSharedPtr<FJsonValue>> JsonSSODomains;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonSSODomains))
		{
			SSODomains.Empty();
			for (const TSharedPtr<FJsonValue>& JsonSSODomain : JsonSSODomains)
			{
				SSODomains.Add(JsonSSODomain->AsString());
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}


	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QuerySSODomains request failed. %s"), *ErrorStr);
	}
}

void FOnlineIdentityMcp::QueryLoggedInUserInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.QueryLoggedInUserInfo"));

	FPendingUserInfoOp PendingOp = UserInfoRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryLoggedInUserInfo complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TSharedPtr<FJsonObject> JsonUser;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonUser) || !JsonUser.IsValid())
		{
			if (JsonUser->HasField(TEXT("id")))
			{
				FString EpicId = JsonUser->GetStringField(TEXT("id"));
				if (!EpicId.IsEmpty() && UserAccounts.Contains(EpicId))
				{
					TSharedRef<FUserOnlineAccountMcp> UserAccount = *UserAccounts.Find(EpicId);
					JsonUser->TryGetStringField(TEXT("lastLogin"), UserAccount->LastLoginDate);
					JsonUser->TryGetBoolField(TEXT("headless"), UserAccount->bHeadless);
					for (auto KeyValueIt = JsonUser->Values.CreateConstIterator(); KeyValueIt; ++KeyValueIt)
					{
						FString Value = JsonUser->GetStringField(KeyValueIt.Key());
						UserAccount->AccountData.Add(KeyValueIt.Key(), Value);
					}
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryLoggedInUserInfo  request failed. %s"), *ErrorStr);
	}
	if (PendingOp.bIsLoggingIn)
	{
		FPendingLoginStatus* PendingLoginStatus = PendingLoginStatusMap.Find(PendingOp.UserId.ToString());
		if (PendingLoginStatus)
		{
			PendingLoginStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::Info, {true, ErrorStr.IsEmpty(), ErrorStr});
			FinalizeAsyncLoginTasks(PendingOp.UserId);
		}
	}
}

void FOnlineIdentityMcp::QueryLoggedInUserMetaData_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.QueryLoggedInUserMetaData"));
	
	FPendingQueryUserMetaDataOp PendingOp = UserQueryMetaDataRequests.FindAndRemoveChecked(HttpRequest);
	
	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryLoggedInUserMetaData complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TSharedPtr<FJsonObject> JsonMetaData;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonMetaData) || !JsonMetaData.IsValid())
		{
			TSharedRef<FUserOnlineAccountMcp>* OnlineAccount = UserAccounts.Find(PendingOp.UserId.ToString());
			if (OnlineAccount)
			{
				(*OnlineAccount)->AccountData.Empty();
				for (auto KeyValueIt = JsonMetaData->Values.CreateConstIterator(); KeyValueIt; ++KeyValueIt)
				{
					FString Value = JsonMetaData->GetStringField(KeyValueIt.Key());
					(*OnlineAccount)->AccountData.Add(KeyValueIt.Key(), Value);
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	
	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryLoggedInUserMetaData request failed. %s"), *ErrorStr);
	}
	
	if (PendingOp.bIsLoggingIn)
	{
		FPendingLoginStatus* PendingLoginStatus = PendingLoginStatusMap.Find(PendingOp.UserId.ToString());
		if (PendingLoginStatus)
		{
			PendingLoginStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::MetaData, {true, ErrorStr.IsEmpty(), ErrorStr});
			FinalizeAsyncLoginTasks(PendingOp.UserId);
		}
	}
}

void FOnlineIdentityMcp::QueryExternalAuths_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineIdentity.QueryExternalAuths"));

	FPendingExternalAuthOp PendingOp = ExternalAuthRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryExternalAuths complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *McpSubsystem->FilterResponseStr(FilterIdentityResponseString(ResponseStr)));

		TSharedPtr<FJsonObject> JsonAuths;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(TEXT("{\"externalauths\":") + ResponseStr + TEXT("}"));
		if (FJsonSerializer::Deserialize(Reader, JsonAuths) || !JsonAuths.IsValid())
		{
			TSharedRef<FUserOnlineAccountMcp>* OnlineAccount = UserAccounts.Find(PendingOp.UserId.ToString());
			if (OnlineAccount)
			{
				(*OnlineAccount)->ExternalAuths.Empty();
				for (const TSharedPtr<FJsonValue>& Entry : JsonAuths->GetArrayField(TEXT("externalauths")))
				{
					FAuthExternalMcp Auth;
					if (Auth.FromJson(Entry->AsObject()))
					{
						if (Auth.Type.IsEmpty())
						{
							ErrorStr = TEXT("No type");
						}
						else if (Auth.UserId.IsEmpty())
						{
							ErrorStr = TEXT("No user id");
						}
						else
						{
							(*OnlineAccount)->ExternalAuths.Add(Auth);
						}
					}
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryExternalAuths request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryExternalAuthsCompleteDelegates(ErrorStr.IsEmpty(), PendingOp.UserId, ErrorStr);

	if (PendingOp.bIsLoggingIn)
	{
		FPendingLoginStatus* PendingLoginStatus = PendingLoginStatusMap.Find(PendingOp.UserId.ToString());
		if (PendingLoginStatus)
		{
			PendingLoginStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::ExternalAuths, {true, ErrorStr.IsEmpty(), ErrorStr});
			FinalizeAsyncLoginTasks(PendingOp.UserId);
		}
	}
}

bool FOnlineIdentityMcp::LogoutInternal(int32 LocalUserNum, const FString& Reason)
{
	UE_LOG_ONLINE(Log, TEXT("Logout user %d. %s"), LocalUserNum, *Reason);

	const TSharedPtr<const FUniqueNetId> UserId = GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("No logged in user found for LocalUserNum=%d"), LocalUserNum);
		TriggerOnLogoutCompleteDelegates(LocalUserNum, false);
		return false;
	}

	ELoginStatus::Type LoginStatus = GetLoginStatus(LocalUserNum);
	const TSharedPtr<FUserOnlineAccountMcp> UserAccount = GetUserAccountMcp(*UserId);

	if (UserAccount.IsValid())
	{
		if (!UserAccount->AuthToken.AccessToken.IsEmpty() && UserAccount->AuthToken.AccessExpires > 0) KillAuthSessionById(UserAccount->AuthToken);
		if (!UserAccount->AuthTokenPurchase.AccessToken.IsEmpty() && UserAccount->AuthTokenPurchase.AccessExpires > 0) KillAuthSessionById(UserAccount->AuthTokenPurchase);

		UserAccount->AuthToken.AuthState = EAuthTokenState::AuthFailed;
		UserAccount->AuthToken.AccessToken.Empty();
	}

	TriggerOnLogoutCompleteDelegates(LocalUserNum, true);
	TriggerOnLoginStatusChangedDelegates(LocalUserNum, LoginStatus, ELoginStatus::NotLoggedIn, *UserId);
	TriggerOnLoginChangedDelegates(LocalUserNum);

	UserAccounts.Remove(UserId->ToString());
	UserIds.Remove(LocalUserNum);

	LogoutXmpp(*UserId);
	return true;
}

bool FOnlineIdentityMcp::PostLoggedInUserMetaData(const FUniqueNetId& UserId, const FString& AttrName, const FString& AttrValue)
{
	FString UserAuth;
	if (GetUserAuth(UserId, UserAuth))
	{
		const FString ErrorStr = TEXT("PostLoggedInUserMetaData request failed. No auth for user");
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	UserPostMetaDataRequests.Add(HttpRequest, {FUniqueNetIdString(UserId), AttrName, AttrValue});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::PostLoggedInUserMetaData_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + QueryOrPostUserMetaDataUrl.Replace(TEXT("`id"), *UserId.ToString()));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), UserAuth);
	HttpRequest->SetVerb(TEXT("POST"));

	FOnlineKeyValuePairMcp KeyValuePair;
	KeyValuePair.Key = AttrName;
	KeyValuePair.Value = AttrValue;
	HttpRequest->SetContentAsString(KeyValuePair.ToJson());

	UE_LOG_ONLINE(Verbose, TEXT("Starting PostLoggedInUserMetaData request."));
	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::QueryAuthSessions(const FAuthTokenMcp& AuthToken)
{
	if (AuthToken.AccessToken.IsEmpty() || AuthToken.AccessExpires <= 0.0) return false;

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::QueryAuthSessions_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + QuerySessionsUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), TEXT("Bearer ") + AuthToken.AccessToken);
	HttpRequest->SetVerb(TEXT("GET"));
	UE_LOG_ONLINE(VeryVerbose, TEXT("QueryAuthSessions request. url=%s, id=%s"), *HttpRequest->GetURL(), *AuthToken.AccountId);
	return HttpRequest->ProcessRequest();
}

const FString& FOnlineIdentityMcp::FilterIdentityResponseString(const FString& ResponseStr)
{
	if (OSSConsoleVariables::CVarVerboseIdentityPayloads.GetValueOnGameThread())
		return ResponseStr;

	static FString PayloadStr = TEXT("<Payload>");
	return PayloadStr;
}

FString FOnlineIdentityMcp::GetUserTokenGrantPayload(const FOnlineAccountCredentials& AccountCredentials)
{
	FString Payload;
	if (AccountCredentials.Type.Equals(TEXT("epic"), ESearchCase::IgnoreCase))
	{
		Payload = FString::Printf(TEXT("grant_type=password&username=%s&password=%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Id),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}
	else if (AccountCredentials.Type.Equals(TEXT("internal"), ESearchCase::IgnoreCase))
	{
		Payload = FString::Printf(TEXT("grant_type=external_auth&external_auth_type=internal&external_auth_token=%s%s%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Id),
		                          *FGenericPlatformHttp::UrlEncode(TEXT(":")),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}
	else if (AccountCredentials.Type.Equals(TEXT("authcode"), ESearchCase::IgnoreCase))
	{
		Payload = FString::Printf(TEXT("grant_type=authorization_code&code=%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}
	else if (AccountCredentials.Type.Equals(TEXT("exchangecode"), ESearchCase::IgnoreCase))
	{
		Payload = FString::Printf(TEXT("grant_type=exchange_code&exchange_code=%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}
	else if (AccountCredentials.Type.Equals(TEXT("refresh"), ESearchCase::IgnoreCase))
	{
		Payload = FString::Printf(TEXT("grant_type=refresh_token&refresh_token=%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}
	else
	{
		Payload = FString::Printf(TEXT("grant_type=external_auth&external_auth_type=%s&external_auth_token=%s"),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Type),
		                          *FGenericPlatformHttp::UrlEncode(AccountCredentials.Token)
		);
	}

	return Payload + TEXT("&includePerms=true");
}

void FOnlineIdentityMcp::StartAsyncLoginTasks(int LocalUserNum, const FUniqueNetId& UserId)
{
	FPendingLoginStatus Status;
	for (int32 Index = 0; Index < (int32)FPendingLoginStatus::FPendingLoginType::Max; ++Index)
	{
		Status.Elements.Add(FPendingLoginStatus::FPendingLoginElement());
	}

	PendingLoginStatusMap.Add(UserId.ToString(), Status);

	QueryLoggedInUserInfo(LocalUserNum, UserId, true);
	QueryLoggedInUserMetaData(LocalUserNum, UserId, true);
	QueryExternalAuths(UserId, true);
	LoginXmpp(UserId);
}

void FOnlineIdentityMcp::FinalizeAsyncLoginTasks(const FUniqueNetId& UserId)
{
	int LocalUserNum;
	if (GetLocalUserIdx(UserId, LocalUserNum))
	{
		FPendingLoginStatus* PendingStatus = PendingLoginStatusMap.Find(UserId.ToString());
		if (PendingStatus)
		{
			// Make sure all tasks are finished
			for (int Index = 0; Index < PendingStatus->Elements.Num(); ++Index)
			{
				if (!PendingStatus->Elements[Index].bFinished) return;
			}

			// Find the first error (if any)
			FString ErrorStr;
			if (!PendingStatus->IsSuccessful())
			{
				for (const FPendingLoginStatus::FPendingLoginElement& Element : PendingStatus->Elements)
				{
					if (Element.ErrorStr.IsEmpty()) continue;
					ErrorStr = Element.ErrorStr;
					break;
				}
			}

			TriggerOnLoginCompleteDelegates(LocalUserNum, PendingStatus->IsSuccessful(), UserId, ErrorStr);
			if (PendingStatus->IsSuccessful())
			{
				TriggerOnLoginStatusChangedDelegates(LocalUserNum, ELoginStatus::NotLoggedIn, ELoginStatus::LoggedIn, UserId);
				TriggerOnLoginChangedDelegates(LocalUserNum);
			}
			QuerySSODomains(UserId);

			const TSharedRef<FUserOnlineAccountMcp>* OnlineAccountPtr = UserAccounts.Find(UserId.ToString());
			if (OnlineAccountPtr)
			{
				const TSharedRef<FUserOnlineAccountMcp> OnlineAccount = *OnlineAccountPtr;
				if (PendingStatus->IsSuccessful())
				{
					if (HasValidPurchaseClient())
					{
						TriggerOnAuthPermissionsUpdateDelegates(OnlineAccount);
						LoginPurchase(LocalUserNum, OnlineAccount->AccountCredentials);
					}
				}
			}

			PendingLoginStatusMap.Remove(UserId.ToString());
		}
	}
}

void FOnlineIdentityMcp::DumpAuthTokens() const
{
	UE_LOG_ONLINE(Verbose, TEXT("User Auth Tokens (%d):"), UserAccounts.Num());
	for (const TPair<FString, TSharedRef<FUserOnlineAccountMcp>>& UserAccount : UserAccounts)
	{
		UE_LOG_ONLINE(Verbose, TEXT("%s"), *GetAuthTokenMcpDebugString(UserAccount.Value->AuthToken));
		UE_LOG_ONLINE(Verbose, TEXT("LastVerify: %s"), *GetAuthTokenVerifyMcpDebugString(UserAccount.Value->AuthTokenVerify));
	}

	UE_LOG_ONLINE(Verbose, TEXT("Client Auth Tokens (%d):"), ClientAuths.Num());
	for (const TPair<FString, TSharedRef<FClientOnlineAuth>>& ClientAuth : ClientAuths)
	{
		UE_LOG_ONLINE(Verbose, TEXT("%s"), *GetAuthTokenMcpDebugString(ClientAuth.Value->AuthToken));
		UE_LOG_ONLINE(Verbose, TEXT("LastVerify: %s"), *GetAuthTokenVerifyMcpDebugString(ClientAuth.Value->AuthTokenVerify));
	}
}

bool FOnlineIdentityMcp::QueryLoggedInUserInfo(int LocalUserNum, const FUniqueNetId& UserId, bool bIsLoggingIn)
{
	FString UserAuth;
	if (!GetUserAuth(UserId, UserAuth))
	{
		const FString ErrorStr = TEXT("QueryLoggedInUserInfo request failed. No auth for user");
		if (bIsLoggingIn)
		{
			FPendingLoginStatus* PendingStatus = PendingLoginStatusMap.Find(UserId.ToString());
			if (PendingStatus)
			{
				PendingStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::Info, {true, false, ErrorStr});
			}
			FinalizeAsyncLoginTasks(UserId);
		}
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	UserInfoRequests.Add(HttpRequest, {LocalUserNum, FUniqueNetIdString(UserId), bIsLoggingIn});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::QueryLoggedInUserInfo_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + QueryUserInfoUrl.Replace(TEXT("`id"), *UserId.ToString()));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), UserAuth);
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting QueryLoggedInUserInfo request."));
	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::QueryLoggedInUserMetaData(int LocalUserNum, const FUniqueNetId& UserId, bool bIsLoggingIn)
{
	FString UserAuth;
	FString ErrorStr;

	if (GetUserAuth(UserId, UserAuth))
	{
		TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(UserId.ToString());
		check(UserAccount);

		if (!(*UserAccount)->HasPermission(FString::Printf(TEXT("account:accounts:%s:metadata"), *UserId.ToString())))
		{
			ErrorStr = TEXT("QueryLoggedInUserMetaData request failed. No permission to read");
		}
	}
	else
	{
		ErrorStr = TEXT("QueryLoggedInUserMetaData request failed. No auth for user");
	}

	if (ErrorStr.IsEmpty())
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserQueryMetaDataRequests.Add(HttpRequest, {LocalUserNum, FUniqueNetIdString(UserId), bIsLoggingIn});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::QueryLoggedInUserMetaData_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + QueryOrPostUserMetaDataUrl.Replace(TEXT("`id"), *UserId.ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
		HttpRequest->SetHeader(TEXT("Authorization"), UserAuth);
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting QueryLoggedInUserMetaData request."));
		return HttpRequest->ProcessRequest();
	}
	else
	{
		if (bIsLoggingIn)
		{
			FPendingLoginStatus* PendingStatus = PendingLoginStatusMap.Find(UserId.ToString());
			if (PendingStatus)
			{
				PendingStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::MetaData, {true, false, ErrorStr});
			}
			FinalizeAsyncLoginTasks(UserId);
		}
		return false;
	}
}

bool FOnlineIdentityMcp::QueryExternalAuths(const FUniqueNetId& LocalUserId, bool bIsLoggingIn)
{
	FString UserAuth;
	if (!GetUserAuth(LocalUserId, UserAuth))
	{
		const FString ErrorStr = TEXT("QueryExternalAuths request failed. No auth for user");
		TriggerOnQueryExternalAuthsCompleteDelegates(false, LocalUserId, ErrorStr);
		if (bIsLoggingIn)
		{
			FPendingLoginStatus* PendingStatus = PendingLoginStatusMap.Find(LocalUserId.ToString());
			if (PendingStatus)
			{
				PendingStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::ExternalAuths, {true, false, ErrorStr});
			}
			FinalizeAsyncLoginTasks(LocalUserId);
		}
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	ExternalAuthRequests.Add(HttpRequest, {FUniqueNetIdString(LocalUserId), {}, bIsLoggingIn});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::QueryExternalAuths_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + QueryExternalAuthsUrl.Replace(TEXT("`id"), *LocalUserId.ToString()));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), UserAuth);
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting QueryExternalAuths request."));
	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::RemoveExternalAuth(const FUniqueNetId& LocalUserId, const FOnlineAccountCredentials& ExternalCredentials)
{
	FString UserAuth;
	FString ErrorStr;
	if (!GetUserAuth(LocalUserId, UserAuth))
	{
		ErrorStr = TEXT("No auth for user");
	}
	if (ExternalCredentials.Type.IsEmpty())
	{
		ErrorStr = TEXT("No valid credentials for external account");
	}


	if (!ErrorStr.IsEmpty())
	{
		TriggerOnRemoveExternalAuthCompleteDelegates(false, LocalUserId, FAuthExternalMcp(), ErrorStr);
		return false;
	}

	FAuthExternalRequestMcp AuthRequest;
	AuthRequest.Type = ExternalCredentials.Type;

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	ExternalAuthRequests.Add(HttpRequest, {FUniqueNetIdString(LocalUserId), AuthRequest, false});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::RemoveExternalAuth_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + RemoveExternalAuthsUrl.Replace(TEXT("`id"), *LocalUserId.ToString()).Replace(TEXT("``type"), *AuthRequest.Type));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), UserAuth);
	HttpRequest->SetVerb(TEXT("DELETE"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting RemoveExternalAuth request."));
	return HttpRequest->ProcessRequest();
}

void FOnlineIdentityMcp::LoginXmpp(const FUniqueNetId& UserId)
{
	int LocalUserIdx = -1;
	if (GetLocalUserIdx(UserId, LocalUserIdx) && GetLoginStatus(UserId) == ELoginStatus::LoggedIn)
	{
		const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->CreateXmppConnection(UserId, false);
		if (XmppConnection.IsValid())
		{
			bShouldBeLoggedInToXmpp = true;
			XmppConnection->Login(UserId.ToString(), GetAuthToken(LocalUserIdx));
			return;
		}
	}

	FPendingLoginStatus* PendingStatus = PendingLoginStatusMap.Find(UserId.ToString());
	if (PendingStatus)
	{
		PendingStatus->SetElementStatus(FPendingLoginStatus::FPendingLoginType::XMPP, {true, false, TEXT("xmpp login skipped")});
	}
	FinalizeAsyncLoginTasks(FUniqueNetIdString(UserId));
}

void FOnlineIdentityMcp::LogoutXmpp(const FUniqueNetId& UserId)
{
	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(UserId);
	if (XmppConnection.IsValid() && XmppConnection->GetLoginStatus() == EXmppLoginStatus::LoggedIn)
	{
		bShouldBeLoggedInToXmpp = false;
		XmppReconnectCountdown = -1.0;
		XmppConnection->Logout();
	}
}

bool FOnlineIdentityMcp::LoginPurchase(int32 LocalUserNum, const FOnlineAccountCredentials& AccountCredentials)
{
	FString ErrorStr;
	const FServicePermissionsMcp* Permissions = ConfigMcp.GetServicePermissionsByName(FServicePermissionsMcp::DefaultPurchaseClient);

	if (LocalUserNum >= MAX_LOCAL_PLAYERS)
	{
		ErrorStr = FString::Printf(TEXT("Invalid LocalUserNum=%d"), LocalUserNum);
	}
	else if (GetLoginStatus(LocalUserNum) == ELoginStatus::LoggedIn)
	{
		if (!Permissions || Permissions->Id.IsEmpty() || Permissions->Key.IsEmpty())
		{
			ErrorStr = TEXT("No valid purchasing auth setup");
		}
		else
		{
			if (AccountCredentials.Type.Equals(TEXT("refresh"), ESearchCase::IgnoreCase))
			{
				ErrorStr = TEXT("Can't refresh purchase auth");
			}
			else if (AccountCredentials.Token.IsEmpty())
			{
				ErrorStr = TEXT("Empty auth token");
			}
		}
	}
	else
	{
		ErrorStr = TEXT("No logged in user. Must loggin first");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("LoginPurchase failed. %s"), *ErrorStr);
		TriggerOnLoginPurchaseCompleteDelegates(LocalUserNum, false, FUniqueNetIdString(), ErrorStr);
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	UserAuthRequests.Add(HttpRequest, {LocalUserNum, AccountCredentials});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::LoginPurchase_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + GrantTokenUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/x-www-form-urlencoded"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), GetBasicAuth(Permissions->Id));
	HttpRequest->SetVerb(TEXT("POST"));
	HttpRequest->SetContentAsString(GetUserTokenGrantPayload(AccountCredentials));

	UE_LOG_ONLINE(Log, TEXT("Sending LoginPurchase request. url=%s, type=%s, id=%s"), *HttpRequest->GetURL(), *AccountCredentials.Type, *AccountCredentials.Id);

	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::QuerySSODomains(const FUniqueNetId& UserId)
{
	TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	QuerySSODomainsRequests.Add(HttpRequest, {FUniqueNetIdString(UserId)});
	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::QuerySSODomains_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + QuerySSODomainsUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetHeader(TEXT("User-Agent"), *GetUserAgent());
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting QuerySSODomains request."));

	return HttpRequest->ProcessRequest();
}

bool FOnlineIdentityMcp::HasValidPurchaseClient() const
{
	const FServicePermissionsMcp* Permissions = ConfigMcp.GetServicePermissionsByName(FServicePermissionsMcp::DefaultPurchaseClient);
	return Permissions && !Permissions->Id.IsEmpty() && !Permissions->Key.IsEmpty();
}

bool FOnlineIdentityMcp::GenerateAuthRedirectUrl(const FUniqueNetId& UserId, const FString& Url, const FOnGenerateAuthRedirectUrlComplete& Delegate, bool bForceRedirect)
{
	FString ErrorStr;

	if (GetRedirectUrl().IsEmpty())
	{
		ErrorStr = TEXT("No redirect URL is configured");;
	}
	else if (!bForceRedirect && !DoesURLContainSSODomain(Url))
	{
		ErrorStr = TEXT("URL does not require single sign-on");
	}
	else
	{
		FPendingExchangeCodeOp PendingOp;
		PendingOp.UserId = FUniqueNetIdString(UserId);
		PendingOp.Delegate = Delegate;
		PendingOp.DestUrl = Url;

		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		ExchangeTokenRequests.Add(HttpRequest, PendingOp);

		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::GenerateExchangeCode_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + ExchangeTokenUrl);
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting GenerateAuthRedirectUrl request."));

		return McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr);
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("GenerateAuthRedirectUrl failed. %s"), *ErrorStr);
		Delegate.ExecuteIfBound(false, UserId, Url);
	}

	return false;
}

bool FOnlineIdentityMcp::GenerateExchangeCode(const FUniqueNetId& UserId)
{
	FPendingExchangeCodeOp PendingOp;
	PendingOp.UserId = FUniqueNetIdString(UserId);

	TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	ExchangeTokenRequests.Add(HttpRequest, PendingOp);

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineIdentityMcp::GenerateExchangeCode_HttpRequestComplete);
	HttpRequest->SetURL(GetBaseUrl() + ExchangeTokenUrl);
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting GenerateExchangeCode request."));

	FString ErrorStr;
	if (McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
	{
		return true;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("GenerateAuthRedirectUrl failed. %s"), *ErrorStr);
	}
	return false;
}

bool FOnlineIdentityMcp::HasExternalAuth(const FUniqueNetId& LocalUserId, const FString& Type) const
{
	const TSharedRef<FUserOnlineAccountMcp>* UserAccount = UserAccounts.Find(LocalUserId.ToString());
	if (!UserAccount)
	{
		return false;
	}

	for (const FAuthExternalMcp& ExternalAuth : (*UserAccount)->ExternalAuths)
	{
		if (ExternalAuth.Type.Equals(Type, ESearchCase::IgnoreCase))
		{
			return true;
		}
	}
	return false;
}

void FOnlineIdentityMcp::OnAuthClientCompleteForAutoLogin(bool bWasSuccessful, const FString& ClientId, const FString& ErrorStr, int LocalUserNum)
{
	ClearOnAuthClientCompleteDelegate_Handle(OnAuthClientCompleteForAutoLoginDelegateHandle);
	TriggerOnLoginCompleteDelegates(LocalUserNum, bWasSuccessful, FUniqueNetIdString(ClientId), ErrorStr);
}

void FOnlineIdentityMcp::TryPendingXmppConnectionNow()
{
	if (bShouldBeLoggedInToXmpp && bShouldReconnectXmpp && XmppReconnectCountdown > 0.0f)
	{
		XmppReconnectCountdown = 0.0f;
	}
}
