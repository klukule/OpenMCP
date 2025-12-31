// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "OnlineSubsystemTypes.h"
#include "McpSharedTypes.h"
#include "McpProfileGroup.generated.h"

class UMcpProfile;
class FOnlineSubsystemMcp;
struct FOnlineNotification;

DECLARE_DELEGATE_ThreeParams(FOnProcessRequestCompleteDelegate, FHttpRequestPtr, FHttpResponsePtr, bool);
DECLARE_DELEGATE_OneParam(FMcpHandleNotification, const FOnlineNotification&);
DECLARE_DELEGATE_OneParam(FMcpGenerateRequestDelegate, UMcpProfile*);

USTRUCT()
struct FBaseUrlContext
{
	GENERATED_USTRUCT_BODY()

public:
	enum EContextCredentials
	{
		CXC_Client,
		CXC_DedicatedServer,
		CXC_Cheater,
		CXC_Public
	};

	FBaseUrlContext() {}

	const FMcpQueryComplete& GetCallback() const { return Callback; }
	const FString& GetUrlConfig() const { return UrlConfig; }
	EContextCredentials GetCredentials() const { return Credentials; }
	inline void SetCallback(const FMcpQueryComplete& InCallback) { Callback = InCallback; }

protected:
	FBaseUrlContext(const FMcpQueryComplete& InCallback, const TCHAR* InUrlConfig, EContextCredentials InCredentials)
		: Callback(InCallback)
		, UrlConfig(InUrlConfig)
		, Credentials(InCredentials) {}

	FMcpQueryComplete Callback;
	FString UrlConfig;
	EContextCredentials Credentials;
};

USTRUCT()
struct MCPPROFILESYS_API FDedicatedServerUrlContext : public FBaseUrlContext
{
	GENERATED_USTRUCT_BODY()

public:
	static FDedicatedServerUrlContext Default;

	FDedicatedServerUrlContext(const FMcpQueryComplete& InCallback = FMcpQueryComplete())
		: FBaseUrlContext(InCallback, TEXT("McpDedicatedServerCommandUrl"), CXC_DedicatedServer) {}
};

USTRUCT()
struct MCPPROFILESYS_API FClientUrlContext : public FBaseUrlContext
{
	GENERATED_USTRUCT_BODY()

public:
	static FClientUrlContext Default;

	FClientUrlContext(const FMcpQueryComplete& InCallback = FMcpQueryComplete())
		: FBaseUrlContext(InCallback, TEXT("McpClientCommandUrl"), CXC_Client) {}
};

USTRUCT()
struct MCPPROFILESYS_API FPublicUrlContext : public FBaseUrlContext
{
	GENERATED_USTRUCT_BODY()

public:
	static FPublicUrlContext Default;

	FPublicUrlContext(const FMcpQueryComplete& InCallback = FMcpQueryComplete())
		: FBaseUrlContext(InCallback, TEXT("McpPublicCommandUrl"), CXC_Public) {}
};

USTRUCT()
struct FProfileEntry
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY()
	FString ProfileId;
	UPROPERTY()
	UMcpProfile* ProfileObject;
};

USTRUCT()
struct FProfilePendingHttpRequest
{
	GENERATED_USTRUCT_BODY()

public:
	UPROPERTY()
	UMcpProfile* SourceProfile;

	FMcpGenerateRequestDelegate GenerateDelegate;
	TSharedPtr<IHttpRequest> HttpRequest;
	FBaseUrlContext::EContextCredentials Context;

	bool IsRequestGenerator() const { return !HttpRequest.IsValid(); }

	FProfilePendingHttpRequest()
		: SourceProfile(nullptr)
		, HttpRequest(nullptr)
		, Context(FBaseUrlContext::CXC_Client) {}
};

UCLASS(config = Engine)
class MCPPROFILESYS_API UMcpProfileGroup : public UObject
{
	GENERATED_UCLASS_BODY()
public:
	FORCEINLINE bool IsInitialized() const { return bIsInitialized; }

	FORCEINLINE void SetPlayerName(const FString& InPlayerName) { PlayerName = InPlayerName; }

	FORCEINLINE FOnlineSubsystemMcp* GetOnlineSubMcp() const { return OnlineSubMcp; }

	FORCEINLINE const FUniqueNetIdWrapper& GetGameAccountId() const { return GameAccountId; }

	FORCEINLINE const FUniqueNetIdWrapper& GetCredentialsAccountId() const { return CredentialsAccountId; }

	FORCEINLINE void SetCredentialsAccountId(const FUniqueNetIdWrapper& AccountId)
	{
		check(AccountId.IsValid());
		CredentialsAccountId = AccountId;
	}

	FORCEINLINE bool IsActingAsServer() const { return bIsServer; }

	FORCEINLINE bool IsLocalPlayer() const { return !IsActingAsServer() && GameAccountId == CredentialsAccountId; }

	UMcpProfile* AddProfile(const FString& ProfileId, TSubclassOf<UMcpProfile> ProfileClass, bool bReplaceExisting);

	template <typename UCLASS_T>
	FORCEINLINE UCLASS_T* AddProfile(const FString& ProfileId, bool bReplaceExisting) { return CastChecked<UCLASS_T>(AddProfile(ProfileId, UCLASS_T::StaticClass(), bReplaceExisting)); }

	UMcpProfile* GetProfile(const FString& ProfileId) const;

	FORCEINLINE const FString& GetPlayerName() const { return PlayerName; }

	FORCEINLINE const FString& GetLockCode() const { return LockCode; }

	void AddLockedProfile(UMcpProfile* Profile);

	void RemoveLockedProfile(UMcpProfile* Profile);

	FORCEINLINE int32 GetProfileLockTimeout() const { return ProfileWriteLockTimeoutSecs; }

	FORCEINLINE void SetProfileLockTimeout(int32 InLockTimeoutSeconds)
	{
		check(InLockTimeoutSeconds > 0);
		ProfileWriteLockTimeoutSecs = InLockTimeoutSeconds;
	}

	void RefreshAllProfiles();

	FORCEINLINE FDateTime GetServerDateTime(const FDateTime& InClientTime = FDateTime::UtcNow()) const { return InClientTime + LocalTimeOffset; }

	FORCEINLINE FDateTime GetClientDateTime(const FDateTime& InServerTime) const { return InServerTime - LocalTimeOffset; }

	FORCEINLINE const FString& GetMcpVersion() const { return LastMcpVersion; }

	bool IsCurrentInterval(const FDateTime& Instant, int32 HoursPerInterval, FDateTime* IntervalEnd = nullptr) const;

	void GetRefreshInterval(FDateTime& StartOut, FDateTime& EndOut, const FDateTime& Center, int32 HoursPerInterval) const;

public:
	FString FormatUrl(const FString& Route, const FString& AccountId, const FString& ProfileId) const;

	FORCEINLINE FString FormatUrl(const FString& Route, const FString& ProfileId = FString()) const { return FormatUrl(Route, GetGameAccountId().ToString(), ProfileId); }

	bool TriggerMcpRpcCommand(UFunction* Function, void* Parameters, UMcpProfile* SourceProfile);

	bool TriggerMcpRpcCommand(const FString& CommandName, const UStruct* Struct, const void* Data, int32 CheckFlags, const FBaseUrlContext& Context, UMcpProfile* SourceProfile);

	void QueueRequest(const TSharedRef<IHttpRequest>& HttpRequest, FBaseUrlContext::EContextCredentials Context, UMcpProfile* SourceProfile, bool bImmediate = false);

	void QueueRequestGenerator(FMcpGenerateRequestDelegate RequestGenerator, UMcpProfile* SourceProfile);

	FMcpQueryComplete GenericHttpRequestCompleteDelegate;

protected:
	friend class UMcpProfileManager;

	virtual void Initialize(FOnlineSubsystemMcp* OnlineSys, bool bIsServer, const FUniqueNetIdWrapper& GameAccountId, const TSharedPtr<const FUniqueNetId>& LocalPlayerAccountId);

private:
	void GenericResponse_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FString FunctionName, FMcpQueryComplete Callback);

	void GenericResponse_HttpRequestAddDelay(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FString FunctionName, FMcpQueryComplete Callback, int32 DelaySecs);

	void QueueRequest_Completed(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnProcessRequestCompleteDelegate OriginalDelegate);

	void HandleRequestGenerator(const FProfilePendingHttpRequest& PendingRequest);

	void SendRequestNow(const FProfilePendingHttpRequest& PendingRequest);

	FString BuildLockedProfilesString() const;

private:
	FOnlineSubsystemMcp* OnlineSubMcp;

	UPROPERTY(Config)
	int32 DelayMcpResults;

	UPROPERTY()
	TArray<FProfileEntry> ProfileList;

	UPROPERTY()
	bool bIsInitialized;

	UPROPERTY()
	FString PlayerName;

	UPROPERTY()
	bool bIsServer;

	FUniqueNetIdWrapper GameAccountId;
	FUniqueNetIdWrapper CredentialsAccountId;

	UPROPERTY()
	FString LastMcpVersion;

	UPROPERTY()
	FTimespan LocalTimeOffset;

	UPROPERTY()
	TArray<FProfilePendingHttpRequest> PendingRequests;

	UPROPERTY()
	bool bIsProcessingRequestGenerator;

	UPROPERTY()
	FString LockCode;

	UPROPERTY()
	TArray<UMcpProfile*> LockedProfiles;

	UPROPERTY()
	FString LockedProfilesString;

	UPROPERTY(Config)
	int32 ProfileWriteLockTimeoutSecs;
};
