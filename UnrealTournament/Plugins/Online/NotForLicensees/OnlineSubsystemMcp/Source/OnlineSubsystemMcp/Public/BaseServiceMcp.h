#pragma once

#include "McpQueryResult.h"
#include "OnlineHttpRequest.h"
#include "OnlineJsonSerializer.h"
#include "OnlineSubsystemTypes.h"
#include "ServiceConfigMcp.h"

class IXmppConnection;
class FOnlineSubsystemMcp;

/**
 * Backend version information
 */
struct FBackendVersion final : FOnlineJsonSerializable
{
	FString McpConfig;
	FString App;
	FString ModuleName;
	FString Branch;
	FString BuildDate;
	FString ServerDate;
	FString Build;
	FString Changelist;
	FString OverridePropertiesVersion;
	FString Version;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("app", App);
		ONLINE_JSON_SERIALIZE("moduleName", ModuleName);
		ONLINE_JSON_SERIALIZE("branch", Branch);
		ONLINE_JSON_SERIALIZE("buildDate", BuildDate);
		ONLINE_JSON_SERIALIZE("serverDate", ServerDate);
		ONLINE_JSON_SERIALIZE("build", Build);
		ONLINE_JSON_SERIALIZE("cln", Changelist);
		ONLINE_JSON_SERIALIZE("overridePropertiesVersion", OverridePropertiesVersion);
		ONLINE_JSON_SERIALIZE("version", Version);
	END_ONLINE_JSON_SERIALIZER
};

/**
 * Delegate fired when querying backend version is complete
 *
 * @param bSuccess true if the operation was successful, false otherwise
 * @param Version the backend version information
 * @param ErrorMessage error message if the operation failed
 */
DECLARE_DELEGATE_ThreeParams(FOnQueryBackendVersionComplete, bool /*bSuccess*/, const FBackendVersion& /*Version*/, const FString& /*ErrorMessage*/);

/**
 * Base class for all services operating against MCP backend
 */
class ONLINESUBSYSTEMMCP_API FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	* @param InIniSectionName ini section name to load configuration from
	* 
	*/
	FBaseServiceMcp(FOnlineSubsystemMcp* InSubsystem, const FString& InIniSectionName);

	/**
	* Destructor
	*/
	virtual ~FBaseServiceMcp() {}

	/** 
	 * Initialize the service
	 */
	virtual void Init();

	/** 
	 * Perform any shutdown actions prior to subsystem being unloaded/shutdown
	 */
	virtual void PreUnload();

	/** 
	 * Shutdown the service
	 */
	virtual void Shutdown();

protected:
	/**
	 * Reload the configuration for this service from the ini file
	 */
	virtual void UpdateConfiguration();

	/**
	 * Update the service configuration
	 *
	 * @param bInit true if called during initialization, false otherwise
	 */
	virtual void UpdateServiceConfig(bool bInit = false);

	/**
	 * Update the service configuration from default ini
	 */
	virtual void UpdateServiceConfigFromDefaultIni();

public:
	/**
	 * Gets current application name
	 * @return application name
	 */
	virtual FString GetAppName();

	/**
	 * Gets current backend environment
	 * @return backend environment
	 */
	virtual FString GetBackendEnvironment();

	/**
	 * Gets base url for this service
	 * @return base url
	 */
	virtual FString GetBaseUrl();

	/**
	 * Appends pagination parameters to the given url
	 *
	 * @param Url the base url
	 * @param Page the paging information
	 * @return the url with pagination appended
	 */
	virtual FString AppendPageUrl(const FString& Url, const FPagedQuery& Page) const;

	/**
	 * Appends region information to the given url
	 *
	 * @param Url the base url
	 * @param Region the region information
	 * @return the url with region information appended
	 */
	virtual FString AppendRegionUrl(const FString& Url, const FRegionInfo& Region) const;

	/**
	 * Gets the user agent string for this service
	 * @return user agent string
	 */
	virtual FString GetUserAgent();

	/**
	 * Gets the basic auth string for the given client id
	 *
	 * @param ClientId the client id
	 * @return the base64-encoded basic auth header value ("Basic <encoded>")
	 */
	virtual FString GetBasicAuth(const FString& ClientId) const;

	/**
	 * Gets the client auth token for the given client id
	 *
	 * @param ClientId the client id
	 * @param OutClientAuth [out] the client auth token ("Bearer <token>")
	 * @return true if the client auth token was retrieved, false otherwise
	 */
	virtual bool GetClientAuth(const FString& ClientId, FString& OutClientAuth) const;

	/**
	 * Gets the client auth token for default app client
	 *
	 * @param OutAuthStr [out] the app client auth token ("Bearer <token>")
	 * @return true if the app client auth token was retrieved, false otherwise
	 */
	virtual bool GetAppClientAuth(FString& OutAuthStr) const;

	/**
	 * Gets the user auth token for the given user id
	 *
	 * @param UserId the user id
	 * @param OutUserAuth [out] the user auth token ("Bearer <token>")
	 * @return true if the user auth token was retrieved, false otherwise
	 */
	virtual bool GetUserAuth(const FUniqueNetId& UserId, FString& OutUserAuth) const;

	/**
	 * Gets the user purchase auth token for the given user id
	 *
	 * @param UserId the user id
	 * @param OutAuthToken [out] the user purchase auth token
	 * @return true if the user purchase auth token was retrieved, false otherwise
	 */
	virtual bool GetUserPurchaseAuth(const FUniqueNetId& UserId, FString& OutAuthToken) const;

	/**
	 * Sets common request headers for the given http request
	 *
	 * @param HttpRequest the http request
	 */
	virtual void SetCommonRequestHeaders(const TSharedRef<IHttpRequest>& HttpRequest) const;

protected:
	/**
	 * Called when an XMPP connection is created
	 * @param Connection the XMPP connection
	 */
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) {}

	/**
	 * Called when an XMPP connection is removed
	 * @param Connection the XMPP connection
	 */
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) {}

	/**
	 * Called when a user's login status changes
	 *
	 * @param UserId the user id
	 * @param LoginStatus the new login status
	 */
	virtual void HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus) {}

public:
	/**
	 * Creates new http request
	 *
	 * @return the http request
	 */
	virtual TSharedRef<FOnlineHttpRequest> CreateOnlineHttpRequest() const;

	/**
	 * Gets the configuration for current service
	 *
	 * @return the MCP service configuration
	 */
	const FServiceConfigMcp& GetMcpConfiguration() const;

	/**
	 * Gets cached backend version information
	 * @return the backend version information
	 */
	const FBackendVersion& GetBackendVersion();

protected:
	/** Queries backend version */
	void QueryBackendVersion(const FOnQueryBackendVersionComplete& Delegate);

	/** Callback for backend version http request */
	void QueryBackendVersion_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

	/**
	 * Performs preflight validation whether backend version request can proceed or not
	 * @param OutErrorStr Error string if validation fails
	 * @return true if the request can proceed, false otherwise
	 */
	bool ValidateBackendVersionRequest(FString& OutErrorStr) const;

	/**
	 * Parses result of HTTP request to the backend and updates service status accordingly
	 * @param HttpRequest Http request
	 * @param HttpResponse Http response
	 * @param bSucceeded Whether the request succeeded
	 * @param McpResult [out] Parsed MCP query result
	 * @return true if the request was successful, false otherwise
	 */
	bool ProcessConnectionStatus(const FHttpRequestPtr& HttpRequest, const FHttpResponsePtr& HttpResponse, bool bSucceeded, FMcpQueryResult& McpResult) const;

protected:
	/** Owning subsystem */
	FOnlineSubsystemMcp* McpSubsystem;

	/** Current service configuration */
	FServiceConfigMcp ConfigMcp;

	/** Name of the additional ini section configuration is loaded from */
	FString IniSectionName;

	/** Current connection status */
	EOnlineServerConnectionStatus::Type ConnectionStatus;

private:
	struct FPendingBackendVersionRequest
	{
		TWeakPtr<FOnlineHttpRequest> HttpRequest;
		FOnQueryBackendVersionComplete CompletionDelegate;
	};

	FBackendVersion BackendVersion;
	FString QueryBackendVersionUrl;
	FPendingBackendVersionRequest PendingBackendVersionRequest;

	friend class FOnlineSubsystemMcp;
};
