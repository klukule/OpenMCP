#pragma once

#include "BaseServiceMcp.h"
#include "IHttpRequest.h"

/**
 * Service for monitoring online connection status
 */
class FOnlineConnectionStatusMcp : public FBaseServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineConnectionStatusMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineConnectionStatusMcp() override {}

	/**
	 * Start periodic connection pings
	 */
	void StartConnectionPing();

	/**
	 * Stop periodic connection pings
	 */
	void StopConnectionPing();

	/**
	 * Tick the service
	 * @param DeltaTime Time since last tick
	 */
	void Tick(float DeltaTime);

private:
	/** Completion callback for ping HTTP request */
	void Ping_HttpRequestComplete(FHttpRequestPtr InHttpRequest, FHttpResponsePtr InHttpResponse, bool bSucceeded);

	/** HTTP request to use for pings */
	FHttpRequestPtr HttpRequest;

	/** Whether to enable periodic pings */
	bool bEnablePing;

	/** Interval between pings in seconds */
	float HttpPingInterval;

	/** Current countdown time until next ping */
	float HttpPingCountdown;
};
