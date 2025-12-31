// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "McpProfileSysPCH.h"
#include "OnlineIdentityMcp.h"
#include "McpProfileGroup.h"
#include "McpProfile.h"
#include "GameServiceMcp.h"
#include "Runtime/JsonUtilities/Public/JsonUtilities.h"
#include "OnlineHttpRequest.h"

FDedicatedServerUrlContext FDedicatedServerUrlContext::Default;
FClientUrlContext FClientUrlContext::Default;

UMcpProfileGroup::UMcpProfileGroup(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bIsInitialized = false;
	bIsServer = false;
	bIsProcessingRequestGenerator = false;
	OnlineSubMcp = nullptr;
	LocalTimeOffset.Zero();
	DelayMcpResults = 0;
	ProfileWriteLockTimeoutSecs = 0;
}

void UMcpProfileGroup::Initialize(FOnlineSubsystemMcp* OnlineSysIn, bool bIsServerIn, const FUniqueNetIdWrapper& GameAccountIdIn, const TSharedPtr<const FUniqueNetId>& LocalPlayerNetId)
{
	check(!bIsInitialized);
	bIsInitialized = true;

	OnlineSubMcp = OnlineSysIn;
	bIsServer = bIsServerIn;
	GameAccountId = GameAccountIdIn;

	if (LocalPlayerNetId.IsValid())
	{
		CredentialsAccountId.SetUniqueNetId(LocalPlayerNetId);
	}
	else
	{
		CredentialsAccountId = GameAccountId;
	}

	PlayerName = GameAccountId.ToString();

	LockCode = FGuid::NewGuid().ToString();
}

UMcpProfile* UMcpProfileGroup::AddProfile(const FString& ProfileId, TSubclassOf<UMcpProfile> ProfileClass, bool bReplaceExisting)
{
	for (FProfileEntry& Entry : ProfileList)
	{
		if (Entry.ProfileId == ProfileId)
		{
			if (bReplaceExisting)
			{
				Entry.ProfileObject = NewObject<UMcpProfile>(GetOuter(), *ProfileClass);
				Entry.ProfileObject->Initialize(this, ProfileId);
			}
			return Entry.ProfileObject;
		}
	}

	FProfileEntry Entry;
	Entry.ProfileId = ProfileId;
	Entry.ProfileObject = NewObject<UMcpProfile>(GetOuter(), *ProfileClass);
	Entry.ProfileObject->Initialize(this, ProfileId);
	ProfileList.Add(Entry);
	return Entry.ProfileObject;
}

UMcpProfile* UMcpProfileGroup::GetProfile(const FString& ProfileId) const
{
	for (const FProfileEntry& Entry : ProfileList)
	{
		if (Entry.ProfileId == ProfileId)
		{
			return Entry.ProfileObject;
		}
	}
	return nullptr;
}

void UMcpProfileGroup::AddLockedProfile(UMcpProfile* Profile)
{
	LockedProfiles.AddUnique(Profile);
	LockedProfilesString = BuildLockedProfilesString();
}

void UMcpProfileGroup::RemoveLockedProfile(UMcpProfile* Profile)
{
	if (LockedProfiles.RemoveSingle(Profile) > 0)
	{
		LockedProfilesString = BuildLockedProfilesString();
	}
}

bool UMcpProfileGroup::IsCurrentInterval(const FDateTime& Instant, int32 HoursPerInterval, FDateTime* IntervalEnd) const
{
	FDateTime Now = GetServerDateTime();

	FDateTime Begin, End;
	GetRefreshInterval(Begin, End, Instant, HoursPerInterval);
	if (IntervalEnd != nullptr)
	{
		*IntervalEnd = End;
	}

	return Now >= Begin && Now < End;
}

void UMcpProfileGroup::GetRefreshInterval(FDateTime& StartOut, FDateTime& EndOut, const FDateTime& Center, int32 HoursPerInterval) const
{
	int32 Year = Center.GetYear();
	int32 Month = Center.GetMonth();
	int32 Day = Center.GetDay();
	FDateTime Today = FDateTime(Year, Month, Day);

	Day = Day + 1;
	int32 DaysInMonth = FDateTime::DaysInMonth(Year, Month);
	if (Day > DaysInMonth)
	{
		Day = 1;
		++Month;
		if (Month > 12)
		{
			Month = 1;
			++Year;
		}
	}
	FDateTime Tomorrow = FDateTime(Year, Month, Day);

	if (HoursPerInterval <= 0)
	{
		StartOut = Today;
		EndOut = Tomorrow;
		return;
	}

	FTimespan Interval = FTimespan::FromHours(HoursPerInterval);

	FDateTime Cutoff = Tomorrow - FTimespan::FromMinutes(59);

	StartOut = Today;
	EndOut = StartOut + Interval;
	while (EndOut < Cutoff)
	{
		if (Center < EndOut)
		{
			return;
		}
		StartOut = EndOut;
		EndOut += Interval;
	}

	EndOut = Tomorrow;
}

void UMcpProfileGroup::RefreshAllProfiles()
{
	for (const FProfileEntry& Entry : ProfileList)
	{
		Entry.ProfileObject->ForceQueryProfile(FMcpQueryComplete());
	}
}

FString UMcpProfileGroup::FormatUrl(const FString& Route, const FString& AccountId, const FString& ProfileId) const
{
	if (OnlineSubMcp && OnlineSubMcp->GetMcpGameService().IsValid())
	{
		FString FinalRoute = Route.Replace(TEXT("`accountId"), *AccountId, ESearchCase::CaseSensitive);
		FinalRoute = FinalRoute.Replace(TEXT("`profileId"), *ProfileId, ESearchCase::CaseSensitive);
		return OnlineSubMcp->GetMcpGameService()->GetBaseUrl() + FinalRoute;
	}
	return FString();
}

bool UMcpProfileGroup::TriggerMcpRpcCommand(UFunction* Function, void* Parameters, UMcpProfile* SourceProfile)
{
	check(Function);
	check(Parameters);
	check(SourceProfile);

	FBaseUrlContext* Context = NULL;
	for (TFieldIterator<UProperty> It(Function); It && (It->PropertyFlags & CPF_Parm); ++It)
	{
		UProperty* Property = *It;

		if (Property->HasAnyPropertyFlags(CPF_RepSkip))
		{
			UStructProperty* StructProperty = Cast<UStructProperty>(Property);
			if (StructProperty && StructProperty->Struct->IsChildOf(FBaseUrlContext::StaticStruct()))
			{
				FBaseUrlContext* Value = (FBaseUrlContext*)Property->ContainerPtrToValuePtr<uint8>(Parameters);
				if (Value)
				{
					Context = Value;
					break;
				}
			}
		}
	}
	check(Context != nullptr);

	return TriggerMcpRpcCommand(Function->GetName(), Function, Parameters, CPF_Parm, *Context, SourceProfile);
}

bool UMcpProfileGroup::TriggerMcpRpcCommand(const FString& CommandName, const UStruct* Struct, const void* Data, int32 CheckFlags, const FBaseUrlContext& Context, UMcpProfile* SourceProfile)
{
	check(Struct);
	check(Data);
	check(SourceProfile);

	FMcpQueryResult QueryResult;
	if (OnlineSubMcp)
	{
		FString CommandRoute;
		static const TCHAR* ConfigSection = TEXT("OnlineSubsystemMcp.McpProfile");
		if (GConfig->GetString(ConfigSection, *Context.GetUrlConfig(), CommandRoute, GEngineIni))
		{
			TSharedRef<FJsonObject> JsonObject = MakeShareable(new FJsonObject());
			if (FJsonObjectConverter::UStructToJsonObject(Struct, Data, JsonObject, CheckFlags,CPF_ReturnParm | CPF_RepSkip))
			{
				FString CommandUrl = FormatUrl(CommandRoute, GetGameAccountId().ToString(), SourceProfile->GetProfileId());
				CommandUrl = CommandUrl.Replace(TEXT("`fname"), *CommandName, ESearchCase::CaseSensitive);

				TSharedRef<FOnlineHttpRequest> HttpRequest = OnlineSubMcp->GetMcpGameService()->CreateOnlineHttpRequest();
				HttpRequest->SetURL(CommandUrl);
				HttpRequest->SetVerb(TEXT("POST"));
				HttpRequest->SetHeader(TEXT("Accept"), TEXT("*/*"));

				if (LockedProfiles.Num() > 0)
				{
					check(ProfileWriteLockTimeoutSecs > 0);

					const FString LockHeader = FString::Printf(TEXT("key=%s; timeout=%d; profileIds=%s"), *LockCode, ProfileWriteLockTimeoutSecs, *LockedProfilesString);
					HttpRequest->SetHeader(TEXT("X-EpicGames-ProfileWriteLock"), LockHeader);
				}

				if (SourceProfile->PrepareRpcCommand(CommandName, HttpRequest, JsonObject))
				{
					if (DelayMcpResults > 0)
					{
						HttpRequest->OnProcessRequestComplete().BindUObject(this, &ThisClass::GenericResponse_HttpRequestAddDelay, CommandName, Context.GetCallback(), DelayMcpResults);
					}
					else
					{
						HttpRequest->OnProcessRequestComplete().BindUObject(this, &ThisClass::GenericResponse_HttpRequestComplete, CommandName, Context.GetCallback());
					}

					QueueRequest(HttpRequest, Context.GetCredentials(), SourceProfile);
					QueryResult.bSucceeded = true;
				}
				else
				{
					QueryResult.ErrorCode = TEXT("InternalError");
					QueryResult.ErrorMessage = NSLOCTEXT("McpProfile", "FailPrepare", "Request failed to prepare");
				}
			}
			else
			{
				QueryResult.ErrorCode = TEXT("InternalError");
				QueryResult.ErrorMessage = NSLOCTEXT("McpProfile", "FailSerialize", "UStruct request failed to convert to JSON");
			}
		}
		else
		{
			QueryResult.ErrorCode = TEXT("InternalError");
			QueryResult.ErrorMessage = FText::Format(NSLOCTEXT("McpProfile", "FailConfig", "Unable to resolve UrlConfig at section '{0}' '{1}'"),
			                                         FText::FromString(ConfigSection), FText::FromString(Context.GetUrlConfig()));
		}
	}
	else
	{
		QueryResult.ErrorCode = TEXT("InternalError");
		QueryResult.ErrorMessage = NSLOCTEXT("McpProfile", "NoMcp", "Request failed due to no Mcp");
	}

	if (!QueryResult.bSucceeded)
	{
		UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: Error dispatching %s %s"), *CommandName, *QueryResult.ErrorMessage.ToString());
		Context.GetCallback().ExecuteIfBound(QueryResult);

		if (!QueryResult.HasBeenHandled())
		{
			GenericHttpRequestCompleteDelegate.ExecuteIfBound(QueryResult);
		}
	}

	return QueryResult.bSucceeded;
}

void UMcpProfileGroup::SendRequestNow(const FProfilePendingHttpRequest& Request)
{
	if (Request.IsRequestGenerator())
	{
		HandleRequestGenerator(Request);
		return;
	}

	check(Request.HttpRequest.IsValid());
	if (Request.SourceProfile)
	{
		Request.SourceProfile->PrepareHttpRequest(Request.HttpRequest.ToSharedRef());
	}
	UE_LOG(LogProfileSys, Verbose, TEXT("MCP-Profile: Dispatching request to %s"), *Request.HttpRequest->GetURL());

	bool bRequestQueued = false;
	check(OnlineSubMcp);
	FGameServiceMcpPtr McpGameService = OnlineSubMcp->GetMcpGameService();
	FString ErrorStr;

	switch (Request.Context)
	{
	case FBaseUrlContext::CXC_Client:
	case FBaseUrlContext::CXC_Public:
		if (CredentialsAccountId.IsValid())
		{
			TSharedRef<IHttpRequest> RequestRef = Request.HttpRequest.ToSharedRef();
			OnlineSubMcp->ProcessRequest(*McpGameService, *CredentialsAccountId, RequestRef, ErrorStr);
			bRequestQueued = true;
		}
		else
		{
			ErrorStr = TEXT("Invalid client CredentialsAccountId.");
		}
		break;
#if WITH_SERVER_CODE
	case FBaseUrlContext::CXC_DedicatedServer:
		{
			const FServicePermissionsMcp* ServicePerms = McpGameService->GetMcpConfiguration().GetServicePermissionsByName(FServicePermissionsMcp::DefaultServer);
			if (ServicePerms != NULL)
			{
				TSharedRef<IHttpRequest> RequestRef = Request.HttpRequest.ToSharedRef();
				OnlineSubMcp->ProcessRequestAsClient(*McpGameService, ServicePerms->Id, RequestRef, ErrorStr);
				bRequestQueued = true;
			}
			else
			{
				ErrorStr = TEXT("Unable to find service permissions for server.");
			}
			break;
		}
#else
	case FBaseUrlContext::CXC_DedicatedServer:
		ErrorStr = TEXT("FATAL: Should not be possible to issue dedicated server commands without WITH_SERVER_CODE");
		break;
#endif // WITH_SERVER_CODE

	case FBaseUrlContext::CXC_Cheater:
		ErrorStr = TEXT("Sending cheat commands from the client/dedicated server is no longer supported");
		break;
	default:
		ErrorStr = TEXT("Invalid request context.");
		break;
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG(LogProfileSys, Warning, TEXT("SendRequestNow Error: %s"), *ErrorStr);
	}

	if (!bRequestQueued)
	{
		UE_LOG(LogProfileSys, Warning, TEXT("Failed to start profile request."));
		Request.HttpRequest->CancelRequest();
	}
}

FString UMcpProfileGroup::BuildLockedProfilesString() const
{
	FString OutString;

	if (LockedProfiles.Num() > 1)
	{
		int32 StringLength = 0;
		for (const UMcpProfile* const Profile : LockedProfiles)
		{
			StringLength += Profile->GetProfileId().Len();
		}

		StringLength += LockedProfiles.Num() - 1;

		OutString.Reserve(StringLength);
	}

	for (const UMcpProfile* const Profile : LockedProfiles)
	{
		if (OutString.Len() > 0)
		{
			OutString.Append(TEXT(","));
		}

		OutString.Append(Profile->GetProfileId());
	}

	return OutString;
}

void UMcpProfileGroup::GenericResponse_HttpRequestAddDelay(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FString FunctionName, FMcpQueryComplete Callback, int32 DelaySecs)
{
	UWorld* World = OnlineSubMcp ? GetWorldForOnline(OnlineSubMcp->GetInstanceName()) : nullptr;
	if (World)
	{
		UE_LOG(LogProfileSys, Log, TEXT("Adding artificial %d second delay to MCP command: %s"), DelaySecs, *FunctionName);
		FTimerHandle ThrowAwayTimer;
		TWeakObjectPtr<UMcpProfileGroup> WeakThis(this);
		World->GetTimerManager().SetTimer(ThrowAwayTimer, FTimerDelegate::CreateLambda([WeakThis, HttpRequest, HttpResponse, bSucceeded, FunctionName, Callback]()
		{
			UMcpProfileGroup* This = WeakThis.Get();
			if (This != nullptr)
			{
				This->GenericResponse_HttpRequestComplete(HttpRequest, HttpResponse, bSucceeded, FunctionName, Callback);
			}
		}), DelaySecs, false);
	}
	else
	{
		UE_LOG(LogProfileSys, Warning, TEXT("Unable to add artificial delay to MCP command: %s"), *FunctionName);
		GenericResponse_HttpRequestComplete(HttpRequest, HttpResponse, bSucceeded, FunctionName, Callback);
	}
}

void UMcpProfileGroup::GenericResponse_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FString FunctionName, FMcpQueryComplete Callback)
{
	if (bSucceeded && HttpResponse.IsValid())
	{
		FString McpVersionHeader = HttpResponse->GetHeader(TEXT("X-EpicGames-McpVersion"));
		if (McpVersionHeader != LastMcpVersion)
		{
			LastMcpVersion = McpVersionHeader;
			UE_LOG(LogProfileSys, Display, TEXT("MCP-Version = %s"), *McpVersionHeader);
		}
	}

	FMcpQueryResult QueryResult;
	TSharedPtr<FJsonValue> JsonPayload = QueryResult.Parse(HttpResponse);

	if (QueryResult.bSucceeded)
	{
		if (JsonPayload.IsValid() && JsonPayload->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject>& JsonObject = JsonPayload->AsObject();

			FDateTime ServerTime;
			if (FDateTime::ParseIso8601(*JsonObject->GetStringField(TEXT("serverTime")), ServerTime))
			{
				LocalTimeOffset = ServerTime - FDateTime::UtcNow();
			}

			const TArray<TSharedPtr<FJsonValue>>* MultiUpdate = nullptr;
			if (JsonObject->TryGetArrayField(TEXT("multiUpdate"), MultiUpdate))
			{
				for (const TSharedPtr<FJsonValue>& Node : *MultiUpdate)
				{
					TSharedPtr<FJsonObject> JsonNode = Node->AsObject();
					FString AuxProfileId = JsonNode->GetStringField(TEXT("profileId"));
					UMcpProfile* AuxProfile = GetProfile(AuxProfileId);
					if (AuxProfile != nullptr)
					{
						AuxProfile->HandleMcpResponse(JsonNode, QueryResult);
					}
				}
			}

			FString MainProfileId = JsonObject->GetStringField(TEXT("profileId"));
			UMcpProfile* MainProfile = GetProfile(MainProfileId);
			if (MainProfile != nullptr)
			{
				MainProfile->HandleMcpResponse(JsonObject, QueryResult);
			}
		}
		else
		{
			FString CorrelationId = HttpRequest->GetHeader(EPIC_CORRELATION_HEADER);
			UE_LOG(LogProfileSys, Error, TEXT("McpProfile::%s %s %d Did not return a JSON object"), *FunctionName, !CorrelationId.IsEmpty() ? *CorrelationId : TEXT("0"), QueryResult.HttpResult);
		}
	}
	else
	{
		FString CorrelationId = HttpRequest->GetHeader(EPIC_CORRELATION_HEADER);
		UE_LOG(LogProfileSys, Error, TEXT("McpProfile::%s %s %d %s - %s %s"), *FunctionName,
		       !CorrelationId.IsEmpty() ? *CorrelationId : TEXT("0"),
		       QueryResult.HttpResult, *QueryResult.ErrorCode,
		       *QueryResult.ErrorMessage.ToString(), *QueryResult.ErrorRaw);
	}

	Callback.ExecuteIfBound(QueryResult);

	if (!QueryResult.HasBeenHandled())
	{
		GenericHttpRequestCompleteDelegate.ExecuteIfBound(QueryResult);
	}
}

void UMcpProfileGroup::QueueRequest(const TSharedRef<IHttpRequest>& HttpRequest, FBaseUrlContext::EContextCredentials Context, UMcpProfile* SourceProfile, bool bImmediate)
{
	FProfilePendingHttpRequest PendingRequest;
	PendingRequest.HttpRequest = HttpRequest;
	PendingRequest.Context = Context;
	PendingRequest.SourceProfile = SourceProfile;
	if (PendingRequest.SourceProfile == nullptr || bImmediate)
	{
		UE_LOG(LogProfileSys, VeryVerbose, TEXT("Sending immediate request"));
		SendRequestNow(PendingRequest);
	}
	else
	{
		HttpRequest->OnProcessRequestComplete().BindUObject(this, &ThisClass::QueueRequest_Completed, HttpRequest->OnProcessRequestComplete());

		PendingRequests.Add(PendingRequest);
		UE_LOG(LogProfileSys, VeryVerbose, TEXT("Queued request, pending total now *%i*"), PendingRequests.Num());

		if (PendingRequests.Num() == 1)
		{
			UE_LOG(LogProfileSys, VeryVerbose, TEXT("Processing only request on queue *%i*"), PendingRequests.Num());
			SendRequestNow(PendingRequests[0]);
		}
	}
}

void UMcpProfileGroup::QueueRequest_Completed(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnProcessRequestCompleteDelegate OriginalDelegate)
{
	UE_LOG(LogProfileSys, Log, TEXT("(%d) %s"), HttpResponse.IsValid() ? HttpResponse->GetResponseCode() : 0, *HttpRequest->GetURL());

	OriginalDelegate.ExecuteIfBound(HttpRequest, HttpResponse, bSucceeded);

	if (PendingRequests.Num() > 0)
	{
		UE_LOG(LogProfileSys, VeryVerbose, TEXT("Finished processing request, removing first of *%i*"), PendingRequests.Num());
		PendingRequests.RemoveAt(0);
		if (PendingRequests.Num() > 0)
		{
			UE_LOG(LogProfileSys, VeryVerbose, TEXT("Processing next request on queue of *%i*"), PendingRequests.Num());
			SendRequestNow(PendingRequests[0]);
			return;
		}
	}
	UE_LOG(LogProfileSys, VeryVerbose, TEXT("No more requests to process. *%i*"), PendingRequests.Num());
}

void UMcpProfileGroup::QueueRequestGenerator(FMcpGenerateRequestDelegate RequestGenerator, UMcpProfile* SourceProfile)
{
	if (bIsProcessingRequestGenerator)
	{
		UE_LOG(LogProfileSys, Error, TEXT("Unsafe to call UMcpProfileGroup::QueueRequestGenerator from a request generator callback! Request is ignored."));
		return;
	}

	FProfilePendingHttpRequest PendingRequest;
	PendingRequest.GenerateDelegate = RequestGenerator;
	PendingRequest.SourceProfile = SourceProfile;

	PendingRequests.Add(PendingRequest);
	UE_LOG(LogProfileSys, VeryVerbose, TEXT("Queued request, pending total now *%i*"), PendingRequests.Num());

	if (PendingRequests.Num() == 1)
	{
		UE_LOG(LogProfileSys, VeryVerbose, TEXT("Processing only request on queue *%i*"), PendingRequests.Num());
		SendRequestNow(PendingRequests[0]);
	}
}

void UMcpProfileGroup::HandleRequestGenerator(const FProfilePendingHttpRequest& PendingRequest)
{
	if (!ensure(PendingRequests.Num() > 0 && PendingRequests[0].IsRequestGenerator()))
	{
		return;
	}

	check(!bIsProcessingRequestGenerator);

	TArray<FProfilePendingHttpRequest> RemainingPendingRequests = PendingRequests;

	RemainingPendingRequests.RemoveAt(0);

	PendingRequests.SetNum(1);

	bIsProcessingRequestGenerator = true;

	PendingRequest.GenerateDelegate.ExecuteIfBound(PendingRequest.SourceProfile);

	bIsProcessingRequestGenerator = false;

	UE_LOG(LogProfileSys, VeryVerbose, TEXT("Finished processing request, removing first of *%i*"), PendingRequests.Num());
	PendingRequests.RemoveAt(0);

	PendingRequests.Append(RemainingPendingRequests);

	if (PendingRequests.Num() > 0)
	{
		UE_LOG(LogProfileSys, VeryVerbose, TEXT("Processing next request on queue of *%i*"), PendingRequests.Num());
		SendRequestNow(PendingRequests[0]);
		return;
	}
	UE_LOG(LogProfileSys, VeryVerbose, TEXT("No more requests to process. *%i*"), PendingRequests.Num());
}
