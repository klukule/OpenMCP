#pragma  once

#include "HttpRetrySystem.h"

#define EPIC_CORRELATION_HEADER TEXT("X-Epic-Correlation-ID")
#define EPIC_ENVIRONMENT_HEADER TEXT("X-Epic-Env")

/**
 * Online HTTP request with retry support implementation
 */
class FOnlineHttpRequest : public FHttpRetrySystem::FRequest
{
public:
	ONLINESUBSYSTEMMCP_API FOnlineHttpRequest(class FOnlineRetryManager& InManager,
	                                          const FHttpRetrySystem::FRetryLimitCountSetting& InRetryLimitCountOverride = FHttpRetrySystem::FRetryLimitCountSetting::Unused(),
	                                          const FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting& InRetryTimeoutRelativeSecondsOverride = FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting::Unused(),
	                                          const FHttpRetrySystem::FRetryResponseCodes& InRetryResponseCodes = FHttpRetrySystem::FRetryResponseCodes());
};
