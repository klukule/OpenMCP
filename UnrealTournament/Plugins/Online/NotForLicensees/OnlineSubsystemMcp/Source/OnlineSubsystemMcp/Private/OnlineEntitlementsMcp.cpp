#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineEntitlementsMcp.h"

FOnlineEntitlementsMcp::FOnlineEntitlementsMcp(FOnlineSubsystemMcp* InSubsystem)
	: FCommerceServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineEntitlementsMcp")),
	  QueryEntitlementsUrl(TEXT("/api/account/`id/entitlements"))
{
	GConfig->GetString(*IniSectionName, TEXT("QueryEntitlementsUrl"), QueryEntitlementsUrl, GEngineIni);
}

TSharedPtr<FOnlineEntitlement> FOnlineEntitlementsMcp::GetEntitlement(const FUniqueNetId& UserId, const FUniqueEntitlementId& EntitlementId)
{
	const FUniqueNetIdString McpUserId = FUniqueNetIdString(UserId);
	for (FUserEntitlementMap::TConstKeyIterator It(UserEntitlementsMap, McpUserId); It; ++It)
	{
		for (FEntitlementNamespaceMap::TConstIterator NamespaceIt(It.Value()); NamespaceIt; ++NamespaceIt)
		{
			const TSharedRef<FOnlineEntitlementMcp>* Entitlement = NamespaceIt.Value().Find(EntitlementId);
			if (Entitlement)
			{
				return *Entitlement;
			}
		}
	}
	return nullptr;
}

TSharedPtr<FOnlineEntitlement> FOnlineEntitlementsMcp::GetItemEntitlement(const FUniqueNetId& UserId, const FString& ItemId)
{
	const FUniqueNetIdString McpUserId = FUniqueNetIdString(UserId);
	for (FUserEntitlementMap::TConstKeyIterator It(UserEntitlementsMap, McpUserId); It; ++It)
	{
		for (FEntitlementNamespaceMap::TConstIterator NamespaceIt(It.Value()); NamespaceIt; ++NamespaceIt)
		{
			for (FEntitlementMap::TConstIterator EntitlementIt(NamespaceIt.Value()); EntitlementIt; ++EntitlementIt)
			{
				if (EntitlementIt.Value()->ItemId == ItemId)
				{
					return EntitlementIt.Value();
				}
			}
		}
	}
	return nullptr;
}

void FOnlineEntitlementsMcp::GetAllEntitlements(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineEntitlement>>& OutUserEntitlements)
{
	const FUniqueNetIdString McpUserId = FUniqueNetIdString(UserId);
	for (FUserEntitlementMap::TConstKeyIterator It(UserEntitlementsMap, McpUserId); It; ++It)
	{
		for (FEntitlementNamespaceMap::TConstKeyIterator NamespaceIt(It.Value(), Namespace); NamespaceIt; ++NamespaceIt)
		{
			for (FEntitlementMap::TConstIterator EntitlementIt(NamespaceIt.Value()); EntitlementIt; ++EntitlementIt)
			{
				OutUserEntitlements.Add(EntitlementIt.Value());
			}
		}
	}
}

bool FOnlineEntitlementsMcp::QueryEntitlements(const FUniqueNetId& UserId, const FString& Namespace, const FPagedQuery& Page)
{
	FString ErrorStr;

	if (UserId.IsValid())
	{
		for (const TPair<FHttpRequestPtr, FPendingRequest>& Pair : EntitlementsRequests)
		{
			if (Pair.Value.UserId == UserId && Pair.Value.Namespace == Namespace)
			{
				// Already a request in flight for this user and namespace - once it completes, it will trigger the delegate
				return true;
			}
		}
	}
	else
	{
		ErrorStr = TEXT("Invalid userid");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryEntitlements request failed. %s"), *ErrorStr);
		TriggerOnQueryEntitlementsCompleteDelegates(false, UserId, Namespace, ErrorStr);
		return false;
	}

	const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
	EntitlementsRequests.Add(HttpRequest, {FUniqueNetIdString(UserId), Namespace});

	HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineEntitlementsMcp::QueryEntitlements_HttpRequestComplete);
	HttpRequest->SetURL(AppendNamespaceUrl(GetBaseUrl() + QueryEntitlementsUrl.Replace(TEXT("`id"), *UserId.ToString()), Namespace));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetVerb(TEXT("GET"));

	UE_LOG_ONLINE(Verbose, TEXT("Starting QueryEntitlements request."));

	if (!McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
	{
		EntitlementsRequests.Remove(HttpRequest);
		return false;
	}
	return true;
}

FString FOnlineEntitlementsMcp::AppendNamespaceUrl(const FString& Url, const FString& Namespace) const
{
	if (Namespace.IsEmpty()) return Url;

	if (Url.Contains("?"))
	{
		return Url + FString::Printf(TEXT("&namespace=%s"), *Namespace);
	}
	else
	{
		return Url + FString::Printf(TEXT("?namespace=%s"), *Namespace);
	}
}

void FOnlineEntitlementsMcp::QueryEntitlements_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineEntitlements.QueryEntitlements"));

	FPendingRequest PendingRequest = EntitlementsRequests.FindAndRemoveChecked(HttpRequest);

	FMcpQueryResult McpResult;
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("QueryEntitlements request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		ResponseStr = TEXT("{\"entitlements\":") + ResponseStr + TEXT("}");

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
		{
			TArray<TSharedPtr<FJsonValue>> JsonEntitlements = JsonObject->GetArrayField(TEXT("entitlements"));
			FEntitlementNamespaceMap& UserEntitlements = UserEntitlementsMap.FindOrAdd(PendingRequest.UserId);
			if (PendingRequest.Namespace.IsEmpty())
			{
				UserEntitlements.Empty();
			}
			else
			{
				FEntitlementMap& NamespaceEntitlements = UserEntitlements.FindOrAdd(PendingRequest.Namespace);
				NamespaceEntitlements.Empty();
			}

			for (TSharedPtr<FJsonValue>& JsonEntitlement : JsonEntitlements)
			{
				FOnlineEntitlementMcp Entitlement;
				if (Entitlement.FromJson(JsonEntitlement->AsObject()) && !Entitlement.Id.IsEmpty())
				{
					if (Entitlement.Namespace.IsEmpty())
					{
						UE_LOG_ONLINE(Warning, TEXT("QueryEntitlements missing entitlement namespace for id=%s"), *Entitlement.Id);
						continue;
					}
					FEntitlementMap& NamespaceEntitlements = UserEntitlements.FindOrAdd(Entitlement.Namespace);
					NamespaceEntitlements.Add(Entitlement.Id, MakeShared<FOnlineEntitlementMcp>(Entitlement));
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

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryEntitlements request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryEntitlementsCompleteDelegates(ErrorStr.IsEmpty(), PendingRequest.UserId, PendingRequest.Namespace, ErrorStr);
}
