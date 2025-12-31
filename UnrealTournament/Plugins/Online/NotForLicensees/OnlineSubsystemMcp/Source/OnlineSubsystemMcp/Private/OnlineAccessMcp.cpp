#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineAccessMcp.h"

//----------------------------------------------------------------------------
// FOnlineServiceStatus

FOnlineServiceStatus::FOnlineServiceStatus(const FOnlineServiceStatus& SourceStatus)
	: AllowedActions(SourceStatus.AllowedActions),
	  ServiceName(SourceStatus.ServiceName),
	  MaintenanceURI(SourceStatus.MaintenanceURI),
	  OutageMessage(SourceStatus.OutageMessage),
	  bIsOutageScheduled(SourceStatus.bIsOutageScheduled),
	  UpcomingOutageTime(SourceStatus.UpcomingOutageTime),
	  Status(SourceStatus.Status),
	  LastStatusTime(SourceStatus.LastStatusTime) {}

bool FOnlineServiceStatus::operator==(const FOnlineServiceStatus& Other) const
{
	if (ServiceName != Other.ServiceName) return false;
	if (MaintenanceURI != Other.MaintenanceURI) return false;
	if (OutageMessage != Other.OutageMessage) return false;
	if (bIsOutageScheduled != Other.bIsOutageScheduled) return false;
	if (UpcomingOutageTime != Other.UpcomingOutageTime) return false;
	if (Status != Other.Status) return false;
	if (LastStatusTime != Other.LastStatusTime) return false;
	return LegacyCompareEqual(AllowedActions, Other.AllowedActions);
}

bool FOnlineServiceStatus::operator!=(const FOnlineServiceStatus& Other) const
{
	return !(*this == Other);
}

FString FOnlineServiceStatus::ToDebugString() const
{
	FString Result = FString::Printf(TEXT("Service: %s / %s"), *ServiceName, *FOnlineAccessMcp::ToString(Status));
	if (bIsOutageScheduled) Result += FString::Printf(TEXT(" going down at %s, for \"%s\", maintenance page %s"), *UpcomingOutageTime.ToString(), *OutageMessage, *MaintenanceURI);
	Result += TEXT(" Actions allowed: ") + FString::Join(AllowedActions.Array(), TEXT(" "));
	Result += FString::Printf(TEXT(" Last updated at: %s"), *LastStatusTime.ToString());
	return Result;
}

//----------------------------------------------------------------------------
// FOnlineAccessMcp

FString FOnlineAccessMcp::ToString(const EServiceStatus ServiceStatus)
{
	switch (ServiceStatus)
	{
	case EServiceStatus::Online:
		return TEXT("Online");
	case EServiceStatus::Restricted:
		return TEXT("Restricted");
	case EServiceStatus::Unknown:
		return TEXT("Unknown");
	case EServiceStatus::Offline:
		return TEXT("Offline");
	case EServiceStatus::Uninitialized:
		return TEXT("Uninitialized");
	default:
		return TEXT("StatusStringTranslationMissing");
	}
}

FOnlineAccessMcp::FOnlineAccessMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineAccessMcp")),
	  bDoPeriodicChecks(false),
	  StatusExpirationSeconds(300),
	  QueryServiceStatusUrl(TEXT("/api/service/bulk/status")) {}

void FOnlineAccessMcp::AddService(const FString& ServiceName)
{
	if (!ServiceName.IsEmpty())
	{
		ServicesToCheck.AddUnique(ServiceName);
	}
}

void FOnlineAccessMcp::AddWarningMinutesUntilDowntime(const FString& ServiceName, uint32 MinutesUntilDowntime)
{
	AddWarningSecondsUntilDowntime(ServiceName, MinutesUntilDowntime * 60);
}

void FOnlineAccessMcp::AddWarningSecondsUntilDowntime(const FString& ServiceName, uint32 SecondsUntilDowntime)
{
	TArray<uint32>& ServiceWarnings = ServiceToSecondsUntilDowntimeWarningsMap.FindOrAdd(ServiceName);
	ServiceWarnings.AddUnique(SecondsUntilDowntime);
	ServiceWarnings.Sort();
}

void FOnlineAccessMcp::DisablePeriodicChecks()
{
	bDoPeriodicChecks = false;
}

void FOnlineAccessMcp::EnablePeriodicChecks()
{
	const FDateTime CurrentTime = FDateTime::UtcNow();
	NextPeriodicCheckTime = CurrentTime + FTimespan::FromSeconds(StatusExpirationSeconds);
	bDoPeriodicChecks = true;
}

bool FOnlineAccessMcp::ExtractServiceStatus(const TSharedPtr<FJsonObject>& JsonObject, FOnlineServiceStatus& OutServiceResponse) const
{
	bool bSuccess = true;
	const FDateTime CurrentTime = FDateTime::UtcNow();
	OutServiceResponse.LastStatusTime = CurrentTime;

	const TArray<TSharedPtr<FJsonValue>>* ActionArrayJson;
	JsonObject->TryGetArrayField(TEXT("allowedActions"), ActionArrayJson);
	if (ActionArrayJson)
	{
		for (const TSharedPtr<FJsonValue>& ActionValue : *ActionArrayJson)
		{
			FString Action;
			if (ActionValue->TryGetString(Action) && !Action.IsEmpty())
			{
				OutServiceResponse.AllowedActions.Add(Action);
			}
		}
	}

	if (!JsonObject->TryGetStringField(TEXT("serviceInstanceId"), OutServiceResponse.ServiceName))
	{
		UE_LOG_ONLINE(Error, TEXT("serviceInstanceId missing from service access response"));
		bSuccess = false;
	}

	JsonObject->TryGetStringField(TEXT("maintenanceURI"), OutServiceResponse.MaintenanceURI);
	JsonObject->TryGetStringField(TEXT("message"), OutServiceResponse.OutageMessage);
	FString MillisecondsToDowntimeString;
	if (JsonObject->TryGetStringField(TEXT("timeToShutdownInMs"), MillisecondsToDowntimeString) && MillisecondsToDowntimeString.IsNumeric())
	{
		OutServiceResponse.UpcomingOutageTime = CurrentTime + FTimespan::FromMilliseconds(FCString::Atoi64(*MillisecondsToDowntimeString));
		OutServiceResponse.bIsOutageScheduled = true;
	}
	else
	{
		OutServiceResponse.bIsOutageScheduled = false;
	}

	FString StatusString;
	if (JsonObject->TryGetStringField(TEXT("status"), StatusString))
	{
		if (StatusString == TEXT("UP"))
		{
			OutServiceResponse.Status = EServiceStatus::Online;
		}
		else if (StatusString == TEXT("DOWN"))
		{
			OutServiceResponse.Status = EServiceStatus::Offline;
		}
		else if (StatusString == TEXT("RESTRICTED"))
		{
			OutServiceResponse.Status = EServiceStatus::Restricted;
		}
		else
		{
			UE_LOG_ONLINE(Error, TEXT("Unexpected status in service access response: %s"), *StatusString);
		}
	}
	else
	{
		UE_LOG_ONLINE(Error, TEXT("status missing from service access response"));
		bSuccess = false;
	}

	return bSuccess;
}

bool FOnlineAccessMcp::IsDowntimeUpcoming(const FString& ServiceName) const
{
	if (ServiceStatusMap.Contains(ServiceName))
	{
		return ServiceStatusMap[ServiceName].bIsOutageScheduled;
	}
	return false;
}

bool FOnlineAccessMcp::ProcessRequest(const TSharedRef<FOnlineHttpRequest>& HttpRequest, FString& OutErrorStr)
{
	const IOnlineIdentityPtr OnlineIdentity = McpSubsystem->GetIdentityInterface();
	const TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(0);

	if (UserId.IsValid())
	{
		const bool bSuccess = McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, OutErrorStr);
		if (bSuccess) UE_LOG_ONLINE(Verbose, TEXT("Started QueryServiceStatus request as user."));
		PendingRequests.Remove(HttpRequest);
		return bSuccess;
	}
	else
	{
		const bool bSuccess = McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest, OutErrorStr);
		if (bSuccess) UE_LOG_ONLINE(Verbose, TEXT("Started QueryServiceStatus request as application client."));
		PendingRequests.Remove(HttpRequest);
		return bSuccess;
	}
}

void FOnlineAccessMcp::QueryAllServices(FOnQueryAccessStatus& Callback)
{
	QueryServices(ServicesToCheck, Callback);
}

void FOnlineAccessMcp::QueryService(const FString& ServiceName, FOnQueryAccessStatus& Callback)
{
	QueryServices({ServiceName}, Callback);
}

void FOnlineAccessMcp::QueryServices(const TArray<FString>& ServiceNames, FOnQueryAccessStatus& Callback)
{
	FString ErrorStr;
	if (ServiceNames.Num() == 0)
	{
		ErrorStr = TEXT("Lightswitch: Can't query empty service list");
	}
	else
	{
		const TSharedPtr<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();

		FString ProcessedUrl = GetBaseUrl() + QueryServiceStatusUrl;
		if (!ProcessedUrl.EndsWith(TEXT("?"))) ProcessedUrl += TEXT("?");

		for (int Index = 0; Index < ServiceNames.Num(); Index++)
		{
			if (Index > 0) ProcessedUrl += TEXT("&");
			ProcessedUrl += FString::Printf(TEXT("serviceId=%s"), *ServiceNames[Index]);
		}

		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineAccessMcp::QueryServiceStatus_HttpRequestComplete);
		HttpRequest->SetURL(ProcessedUrl);
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("GET"));

		PendingRequests.Add(HttpRequest, {ServiceNames, Callback});

		ProcessRequest(HttpRequest.ToSharedRef(), ErrorStr);
	}

	if (!ErrorStr.IsEmpty())
	{
		Callback.ExecuteIfBound(false, FOnlineServiceStatusMap(), ErrorStr);
	}
}

bool FOnlineAccessMcp::RemoveService(const FString& ServiceName)
{
	return ServicesToCheck.Remove(ServiceName) > 0;
}

void FOnlineAccessMcp::SetStatusExpirationSeconds(const float& NewStatusExpirationSeconds)
{
	if (NewStatusExpirationSeconds <= 0.0f)
	{
		UE_LOG_ONLINE(Warning, TEXT("A %f second service status expiration is not valid. Keeping %f seconds until status expiration."), NewStatusExpirationSeconds, StatusExpirationSeconds);
		return;
	}

	if (StatusExpirationSeconds > NewStatusExpirationSeconds && bDoPeriodicChecks)
	{
		NextPeriodicCheckTime -= FTimespan::FromSeconds(StatusExpirationSeconds - NewStatusExpirationSeconds);
	}

	StatusExpirationSeconds = NewStatusExpirationSeconds;
}

void FOnlineAccessMcp::Init()
{
	UpdateConfiguration();
	UpdateServiceConfig(true);

	GConfig->GetString(*IniSectionName, TEXT("QueryServiceStatusUrl"), QueryServiceStatusUrl, GEngineIni);
	GConfig->GetFloat(*IniSectionName, TEXT("ServiceStatusExpirationSeconds"), StatusExpirationSeconds, GEngineIni);

	UpdateConfiguration();
	UpdateServiceConfig(true);
}

void FOnlineAccessMcp::Shutdown()
{
	bDoPeriodicChecks = false;
	for (const TPair<FHttpRequestPtr, FPendingServiceStatusRequest>& PendingRequest : PendingRequests)
	{
		PendingRequest.Key->OnProcessRequestComplete().Unbind();
		PendingRequest.Key->CancelRequest();
	}
	PendingRequests.Empty();
	OnServiceStatusChangedDelegates.Clear();
	OnUpcomingDowntimeWarningDelegates.Clear();
}

void FOnlineAccessMcp::Tick(float DeltaTime)
{
	if (!bDoPeriodicChecks) return;

	const FDateTime CurrentTime = FDateTime::UtcNow();
	if (NextPeriodicCheckTime < CurrentTime)
	{
		UE_LOG_ONLINE(Verbose, TEXT("Initiating periodic service access check"));
		NextPeriodicCheckTime += FTimespan::FromSeconds(StatusExpirationSeconds);
		FOnQueryAccessStatus Callback;
		QueryServices(ServicesToCheck, Callback);
	}

	// Trigger any warnings that are due since the last tick
	TArray<FString> ServiceNames;
	ServiceToSecondsUntilDowntimeWarningsMap.GenerateKeyArray(ServiceNames);

	for (FString ServiceName : ServiceNames)
	{
		if (OnUpcomingDowntimeWarningDelegates.IsBound())
		{
			const FOnlineServiceStatus* ServiceStatus = ServiceStatusMap.Find(ServiceName);
			if (ServiceStatus && ServiceStatus->bIsOutageScheduled)
			{
				for (const uint32 Threshold : ServiceToSecondsUntilDowntimeWarningsMap[ServiceName])
				{
					FDateTime TriggerTime = ServiceStatus->UpcomingOutageTime - FTimespan::FromSeconds(Threshold);

					if (TriggerTime < CurrentTime - FTimespan::FromSeconds(DeltaTime)) break;
					if (TriggerTime < CurrentTime)
					{
						TriggerOnUpcomingDowntimeWarningDelegates(*ServiceStatus, Threshold);
					}
				}
			}
		}
		else
		{
			UE_LOG_ONLINE(Error, TEXT("Downtime warning intervals registered for service %s but no delegates listening!"), *ServiceName);
		}
	}
}

const FOnlineServiceStatusMap& FOnlineAccessMcp::GetAllCachedStatuses() const
{
	return ServiceStatusMap;
}

bool FOnlineAccessMcp::GetCachedStatus(const FString& ServiceName, FOnlineServiceStatus& OutStatus) const
{
	if (ServiceStatusMap.Contains(ServiceName))
	{
		OutStatus = ServiceStatusMap[ServiceName];
		return true;
	}
	return false;
}

TArray<FString> FOnlineAccessMcp::GetServices() const
{
	return ServicesToCheck;
}

float FOnlineAccessMcp::GetStatusExpirationSeconds() const
{
	return StatusExpirationSeconds;
}

void FOnlineAccessMcp::QueryServiceStatus_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("FOnlineAccessMcp.QueryServiceStatus"));

	FOnlineServiceStatusMap ServiceResponseMap;

	FPendingServiceStatusRequest PendingRequest = PendingRequests.FindAndRemoveChecked(HttpRequest);

	FString ErrorStr;
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryServiceStatus request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		const TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(MoveTemp(ResponseStr));

		TArray<TSharedPtr<FJsonValue>> ResponseJsonArray;
		if (FJsonSerializer::Deserialize(JsonReader, ResponseJsonArray))
		{
			for (const TSharedPtr<FJsonValue>& JsonResponse : ResponseJsonArray)
			{
				TSharedPtr<FJsonObject> ResponseJsonObject = JsonResponse->AsObject();
				FOnlineServiceStatus Response;
				Response.Status = EServiceStatus::Unknown;
				if (ResponseJsonObject.IsValid() && ExtractServiceStatus(ResponseJsonObject, Response))
				{
					ServiceResponseMap.Add(Response.ServiceName, Response);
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


	if (!ErrorStr.IsEmpty()) UE_LOG_ONLINE(Warning, TEXT("QueryServiceStatus request failed. %s"), *ErrorStr);

	PendingRequest.Callback.ExecuteIfBound(bSucceeded, ServiceResponseMap, ErrorStr);

	for (const TPair<FString, FOnlineServiceStatus>& Response : ServiceResponseMap)
	{
		const FString& ServiceName = Response.Key;
		const FOnlineServiceStatus& NewStatus = Response.Value;

		FOnlineServiceStatus* OldStatus = ServiceStatusMap.Find(ServiceName);
		if (!OldStatus || *OldStatus != NewStatus) TriggerOnServiceStatusChangedDelegates(NewStatus);
		ServiceResponseMap.Add(ServiceName, NewStatus);
	}
}
