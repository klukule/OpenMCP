#pragma once

#include "IHttpRequest.h"
#include "IHttpResponse.h"
#include "OnlineError.h"
#include "OnlineNotification.h"

typedef TSharedPtr<IHttpResponse, ESPMode::ThreadSafe> FHttpResponsePtr;

/**
 * Response structure for OSS MCP calls
 */
struct ONLINESUBSYSTEMMCP_API FMcpQueryResult : FOnlineError
{
	FMcpQueryResult(const FOnlineError& BaseError)
		: FOnlineError(BaseError),
		  bHasBeenHandled(false) {}

	FMcpQueryResult(const bool bSucceededIn = false)
		: FOnlineError(bSucceededIn),
		  bHasBeenHandled(false) {}

	/**
	 * Parse the HTTP response as JSON and extract common values
	 * @param Output Response metadata (status code, error code/message, etc)
	 * @param HttpResponse The HTTP response to parse from
	 * @return Parsed result content or nullptr if parsing failed (or 204 No Content)
	 */
	static TSharedPtr<FJsonValue> Parse(FOnlineError& Output, FHttpResponsePtr HttpResponse);

	/**
	 * Parse the HTTP response as JSON and extract common values
	 * @param HttpResponse The HTTP response to parse from
	 * @return Parsed result content or nullptr if parsing failed (or 204 No Content)
	 */
	TSharedPtr<FJsonValue> Parse(FHttpResponsePtr HttpResponse);

	void SetAsHandled() { bHasBeenHandled = true; }
	bool HasBeenHandled() const { return bHasBeenHandled; }

	FOnlineNotification PrimaryNotification;

private:
	bool bHasBeenHandled;
};

DECLARE_DELEGATE_OneParam(FMcpQueryComplete, const FMcpQueryResult& /*QueryResult*/);
