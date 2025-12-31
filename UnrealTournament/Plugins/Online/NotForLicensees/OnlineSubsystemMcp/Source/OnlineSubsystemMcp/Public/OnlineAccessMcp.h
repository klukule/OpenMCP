#pragma once

#include "BaseServiceMcp.h"
#include "OnlineDelegateMacros.h"

/**
 * Service status enumeration
 */
enum class EServiceStatus
{
	/** Service is online and operational */
	Online,
	/** Service is experiencing degraded performance */
	Restricted,
	/** Service status is unknown */
	Unknown,
	/** Service is offline */
	Offline,
	/** Service status is uninitialized */
	Uninitialized
};

/**
 * Status of monitored online service
 */
struct FOnlineServiceStatus
{
	FOnlineServiceStatus() = default;
	FOnlineServiceStatus(const FOnlineServiceStatus& SourceStatus);

	bool operator==(const FOnlineServiceStatus& Other) const;
	bool operator!=(const FOnlineServiceStatus& Other) const;

	/** Get debug string for service status */
	FString ToDebugString() const;

	/** Allowed actions for the service during the maintenance */
	TSet<FString> AllowedActions;

	/** Name of the service */
	FString ServiceName;

	/** URI for maintenance information */
	FString MaintenanceURI;

	/** Message associated with the outage */
	FString OutageMessage;

	/** Whether there is a scheduled outage */
	bool bIsOutageScheduled;

	/** Date of the upcoming outage */
	FDateTime UpcomingOutageTime;

	/** Current status of the service */
	EServiceStatus Status;

	/** Last time the status was updated */
	FDateTime LastStatusTime;
};

typedef TMap<FString, FOnlineServiceStatus> FOnlineServiceStatusMap;

/** Callback when querying access status is complete */
DECLARE_DELEGATE_ThreeParams(FOnQueryAccessStatus, bool /*bSuccess*/, const FOnlineServiceStatusMap& /*ServiceStatusMap*/, const FString& /*ErrorMessage*/);

/** Callback when service status changes */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnServiceStatusChanged, const FOnlineServiceStatus& /*ServiceStatus*/);
typedef FOnServiceStatusChanged::FDelegate FOnServiceStatusChangedDelegate;

/** Callback when upcoming downtime warning is triggered */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnUpcomingDowntimeWarning, const FOnlineServiceStatus& /*ServiceStatus*/, uint32 /*TimeUntilDowntime*/);
typedef FOnUpcomingDowntimeWarning::FDelegate FOnUpcomingDowntimeWarningDelegate;

/**
 * Service for querying availability status of online services - Lightswitch
 */
class ONLINESUBSYSTEMMCP_API FOnlineAccessMcp : public FBaseServiceMcp
{
public:
	static FString ToString(EServiceStatus ServiceStatus);

	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineAccessMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineAccessMcp() override {}

	//~ Begin FBaseServiceMcp interface
	virtual void Init() override;
	virtual void Shutdown() override;
	//~ End FBaseServiceMcp interface

	/**
	 * Tick the service
	 * @param DeltaTime Time since last tick
	 */
	void Tick(float DeltaTime);

	/**
	 * Add a service to be monitored
	 * @param ServiceName Name of the service to monitor
	 */
	void AddService(const FString& ServiceName);

	/**
	 * Remove a service from being monitored
	 * @param ServiceName Name of the service to stop monitoring
	 * @return true if service was removed, false if service was not found
	 */
	bool RemoveService(const FString& ServiceName);

	/**
	 * Get list of monitored services
	 * @return Array of service names
	 */
	TArray<FString> GetServices() const;

	/**
	 * Add a warning threshold for upcoming downtime for given service
	 * @param ServiceName Name of the service to monitor
	 * @param MinutesUntilDowntime Minutes until downtime to trigger warning
	 */
	void AddWarningMinutesUntilDowntime(const FString& ServiceName, uint32 MinutesUntilDowntime);

	/**
	 * Add a warning threshold for upcoming downtime for given service
	 * @param ServiceName Name of the service to monitor
	 * @param SecondsUntilDowntime Seconds until downtime to trigger warning
	 */
	void AddWarningSecondsUntilDowntime(const FString& ServiceName, uint32 SecondsUntilDowntime);

	/**
	 * Enable periodic checks for all monitored services
	 */
	void EnablePeriodicChecks();

	/**
	 * Disable periodic checks for all monitored services
	 */
	void DisablePeriodicChecks();

	/**
	 * Check if downtime is upcoming for given service
	 * @param ServiceName Name of the service to check
	 * @return true if downtime is upcoming, false otherwise
	 */
	bool IsDowntimeUpcoming(const FString& ServiceName) const;

	/**
	 * Query status of all monitored services
	 * @param Callback Delegate to be called when query is complete
	 */
	void QueryAllServices(FOnQueryAccessStatus& Callback);

	/**
	 * Query status of a specific service
	 * @param ServiceName Name of the service to query
	 * @param Callback Delegate to be called when query is complete
	 */
	void QueryService(const FString& ServiceName, FOnQueryAccessStatus& Callback);

	/**
	 * Query status of specific services
	 * @param ServiceNames Names of the services to query
	 * @param Callback Delegate to be called when query is complete
	 */
	void QueryServices(const TArray<FString>& ServiceNames, FOnQueryAccessStatus& Callback);

	/** 
	 * Get the status expiration time in seconds - how often to check service status
	 */
	float GetStatusExpirationSeconds() const;

	/** 
	 * Set the status expiration time in seconds - how often to check service status
	 */
	void SetStatusExpirationSeconds(const float& NewStatusExpirationSeconds);

	/** 
	 * Get all cached service statuses
	 */
	const FOnlineServiceStatusMap& GetAllCachedStatuses() const;

	/**
	 * Get cached status of a specific service
	 * @param ServiceName Name of the service to get status for
	 * @param OutStatus Out parameter to receive the service status
	 * @return true if service status was found, false otherwise
	 */
	bool GetCachedStatus(const FString& ServiceName, FOnlineServiceStatus& OutStatus) const;

	/**
	 * Delegate called when service status changes
	 * @param ServiceStatus Updated service status
	 */
	DEFINE_ONLINE_DELEGATE_ONE_PARAM(OnServiceStatusChanged, const FOnlineServiceStatus& /*ServiceStatus*/);

	/**
	 * Delegate called when upcoming downtime warning is triggered
	 * @param ServiceStatus Service status
	 * @param TimeUntilDowntime Time in seconds until downtime
	 */
	DEFINE_ONLINE_DELEGATE_TWO_PARAM(OnUpcomingDowntimeWarning, const FOnlineServiceStatus& /*ServiceStatus*/, uint32 /*TimeUntilDowntime*/);

private:
	/** Extract service status from JSON object */
	bool ExtractServiceStatus(const TSharedPtr<FJsonObject>& JsonObject, FOnlineServiceStatus& OutServiceResponse) const;

	/** Process HTTP request for querying service status */
	bool ProcessRequest(const TSharedRef<FOnlineHttpRequest>& HttpRequest, FString& OutErrorStr);

	/** Service status query completion callback */
	void QueryServiceStatus_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);

private:
	/** List of services to monitor */
	TArray<FString> ServicesToCheck;

	/** Current status of monitored services */
	FOnlineServiceStatusMap ServiceStatusMap;

	/** Whether to perform periodic checks */
	bool bDoPeriodicChecks;

	/** How often to check service status in seconds */
	float StatusExpirationSeconds;

	/** Time for next periodic check */
	FDateTime NextPeriodicCheckTime;

	/** Map of downtime warning thresholds in minutes for each service */
	TMap<FString, TArray<uint32>> ServiceToSecondsUntilDowntimeWarningsMap;

	/** API endpoint for querying service status */
	FString QueryServiceStatusUrl;

	struct FPendingServiceStatusRequest
	{
		TArray<FString> ServiceNames;
		FOnQueryAccessStatus Callback;
	};

	/** Inflight requests */
	TMap<FHttpRequestPtr, FPendingServiceStatusRequest> PendingRequests;
};
