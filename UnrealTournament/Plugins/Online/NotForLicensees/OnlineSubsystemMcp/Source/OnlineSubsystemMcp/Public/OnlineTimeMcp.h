#pragma once

#include "OnlineTimeInterface.h"

/**
 * MCP implementation of the online time interface
 */
class FOnlineTimeMcp : public IOnlineTime, public FGameServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineTimeMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineTimeMcp() override {}

	//~ Begin IOnlineTime interface
	virtual bool QueryServerUtcTime() override;
	virtual FString GetLastServerUtcTime() override;
	//~ End IOnlineTime interface

private:
	/** Completion callback for timestamp HTTP request */
	void HttpRequestComplete(FHttpRequestPtr InHttpRequest, FHttpResponsePtr InHttpResponse, bool bSucceeded);

	FString TimeStampUrl;
	TSharedRef<IHttpRequest> HttpRequest;
	FString LastServerUtcTime;
};
