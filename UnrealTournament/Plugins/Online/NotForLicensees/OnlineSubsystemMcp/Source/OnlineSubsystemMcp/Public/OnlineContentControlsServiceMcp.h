#pragma once

#include "BaseServiceMcp.h"
#include "OnlineContentControlsServiceMcpTypes.h"

// ----------------------------------------------------------------------------------------------------
// FOnlineContentControlsServiceMcp

/**
 * MCP Parental controls service
 */
class ONLINESUBSYSTEMMCP_API FOnlineContentControlsServiceMcp : public FBaseServiceMcp, public TSharedFromThis<FOnlineContentControlsServiceMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineContentControlsServiceMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineContentControlsServiceMcp() override {}

protected:
	//~ Begin FBaseServiceMcp Interface
	virtual void UpdateConfiguration() override;
	//~ End FBaseServiceMcp Interface

public:
	TSharedPtr<const FUniqueNetId> GetUserId(int ControllerId) const;

	void DownloadUser(int ControllerId, const FOnContentControlsServiceDownloadUserComplete& Callback);
	void CreateUser(int ControllerId, FString Pin, FString PinConfirm, const FOnContentControlsServiceCreateUserComplete& Callback);
	void VerifyUser(int ControllerId, FString Pin, const FOnContentControlsServiceVerifyUserComplete& Callback);

	void DownloadRules(int ControllerId, FString Namespace, const FOnContentControlsServiceDownloadRulesComplete& Callback);
	void UpdateRules(int ControllerId, FString Namespace, const FContentControlsRules& Rules, FString Pin, const FOnContentControlsServiceUpdateRulesComplete& Callback);

private:
	void DownloadUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceDownloadUserComplete Callback);
	void CreateUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceCreateUserComplete Callback);
	void VerifyUser_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceVerifyUserComplete Callback);

	void DownloadRules_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceDownloadRulesComplete Callback);
	void UpdateRules_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, const FOnContentControlsServiceUpdateRulesComplete Callback);

	FString DownloadUserUrl;
	FString CreateUserUrl;
	FString VerifyUserUrl;
	FString DownloadRulesUrl;
	FString UpdateRulesUrl;
};
