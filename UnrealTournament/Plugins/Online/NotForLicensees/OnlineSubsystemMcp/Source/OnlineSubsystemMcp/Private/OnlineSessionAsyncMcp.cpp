#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineSessionAsyncMcp.h"
#include "OnlineSessionJsonMcp.h"
#include "SocketSubsystem.h"

namespace OSSConsoleVariables
{
	// CVars
	TAutoConsoleVariable<int32> CVarVerboseSessionOutPayloads(
		TEXT("OSS.VerboseSessionOutPayloads"),
		0,
		TEXT("Enables verbose outgoing payloads\n1 Enables logging. 0 disables logging."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarVerboseSessionInPayloads(
		TEXT("OSS.VerboseSessionInPayloads"),
		0,
		TEXT("Enables verbose incoming payloads\n1 Enables logging. 0 disables logging."),
		ECVF_Default);
}


FString FilterSessionRequestString(const FString& RequestString)
{
	if (OSSConsoleVariables::CVarVerboseSessionOutPayloads.GetValueOnAnyThread())
	{
		return RequestString;
	}
	else
	{
		static FString PayloadStr = TEXT("<Payload>");
		return PayloadStr;
	}
}

static FString FilterSessionResponseString(const FString& ResponseString)
{
	if (OSSConsoleVariables::CVarVerboseSessionInPayloads.GetValueOnGameThread())
	{
		return ResponseString;
	}
	else
	{
		static FString PayloadStr = TEXT("<Payload>");
		return PayloadStr;
	}
}

void FOnlineAsyncTaskMcpSessionBased::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	if (bUpdatesSession)
	{
		FNamedOnlineSessionMcp* NamedSession = (FNamedOnlineSessionMcp*)SessionInt->GetNamedSession(SessionName);
		if (NamedSession)
		{
			NamedSession->SetUpdating(false);
			if (bWasSuccessful)
			{
				NamedSession->Touch(0.0);
			}
		}
	}
	FOnlineAsyncTaskBasic::Finalize();
}

void FOnlineAsyncTaskMcpSessionBased::TriggerDelegates()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	SessionInt->UpdateConnectionStatus(ConnectionStatus);
	
	FOnlineAsyncTaskBasic::TriggerDelegates();
}

bool FOnlineAsyncTaskMcpSessionBased::ProcessConnectionStatus(const FHttpRequestPtr HttpRequest, const FHttpResponsePtr HttpResponse, bool bSucceeded, FString& ErrorStr)
{
	FMcpQueryResult Result;
	Result.Parse(HttpResponse);

	if (!Result.bSucceeded)
	{
		if (Result.HttpResult == 400)
		{
			ConnectionStatus = HandleBadRequest(Result);
		}
		else if (Result.HttpResult == 404)
		{
			ConnectionStatus = EOnlineServerConnectionStatus::InvalidSession;
		}

		FString CorrelationId = TEXT("0");
		if (HttpRequest.IsValid()) CorrelationId = HttpRequest->GetHeader(EPIC_CORRELATION_HEADER);
		if (CorrelationId.IsEmpty() && HttpResponse.IsValid()) CorrelationId = HttpResponse->GetHeader(EPIC_CORRELATION_HEADER);

		ErrorStr = FString::Printf(TEXT("Invalid response. CorrId=%s code=%d errorcode=%s errormessage=%s errorraw=%s"), *CorrelationId, Result.HttpResult, *Result.ErrorCode, *Result.ErrorMessage.ToString(), *Result.ErrorRaw);

		if (Result.HttpResult == 401 && Result.ErrorCode.StartsWith(TEXT("errors.com.epicgames.common.authentication.token_verification_failed")))
		{
			Subsystem->GetMcpIdentityService()->HandleConnectionDenied(HttpRequest, HttpResponse, bSucceeded, Result);
		}
	}

	return ErrorStr.IsEmpty();
}

EOnlineServerConnectionStatus::Type FOnlineAsyncTaskMcpSessionBased::HandleBadRequest(const FMcpQueryResult& Result)
{
	return EOnlineServerConnectionStatus::Normal;
}

FString FOnlineAsyncTaskMcpCreateSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpCreateSession bWasSuccessful: %d Session:%s"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpCreateSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);
	TSharedRef<FJsonObject> JsonObjectRef = JsonObject.ToSharedRef();

	if (Session)
	{
		if (bWasSuccessful)
		{
			check(!Session->SessionInfo.IsValid());

			const TSharedRef<FOnlineSessionInfoMcp> SessionInfo = MakeShared<FOnlineSessionInfoMcp>();
			const TSharedRef<FInternetAddr> Address = ISocketSubsystem::Get()->CreateInternetAddr();
			SessionInfo->HostAddr = Address;
			Session->SessionInfo = SessionInfo;

			ReadNamedSession(Subsystem->GetInstanceName(), JsonObjectRef, Session);
			if (Session->SessionInfo.IsValid())
			{
				SessionInt->RegisterLocalPlayers(Session);
				Session->SessionState = EOnlineSessionState::Pending;
			}
			else
			{
				UE_LOG_ONLINE(Warning, TEXT("CreateSession failed to parse session %s"), *SessionName.ToString());
				bWasSuccessful = false;
			}
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}

	if (!bWasSuccessful)
	{
		SessionInt->RemoveNamedSession(SessionName);
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpCreateSession::TriggerDelegates()
{
	FOnlineAsyncTaskMcpSessionBased::TriggerDelegates();

	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnCreateSessionCompleteDelegates(SessionName, bWasSuccessful);
}

void FOnlineAsyncTaskMcpCreateSession::Initialize()
{
	FHttpRequestCompleteDelegate CreateDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpCreateSession::CreateInternetSession_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	FString RequestUrl = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->CreateSessionUrl);
	FString Verb = TEXT("POST");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestUrl, Verb, JsonRequestStr, CreateDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending CreateInternetSession request. url=%s, json=%s"), *RequestUrl, *FilterSessionRequestString(JsonRequestStr));
	}
}

void FOnlineAsyncTaskMcpCreateSession::CreateInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.CreateInternetSession"));

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("CreateSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));


		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			bWasSuccessful = JsonObject->HasField(TEXT("id"));
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("CreateSession request failed. %s"), *ErrorStr);
		bWasSuccessful = false;
	}

	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpDestroySession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpDestroySession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpDestroySession::Finalize()
{
	const IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	if (SessionInt.IsValid())
	{
		const FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);
		if (Session)
		{
			SessionInt->RemoveNamedSession(SessionName);
			if (SessionInt->GetNumSessions() == 0)
			{
				IOnlineVoicePtr VoiceInt = Subsystem->GetVoiceInterface();
				if (VoiceInt.IsValid())
				{
					if (!Subsystem->IsDedicated())
					{
						// Stop local talkers
						VoiceInt->UnregisterLocalTalkers();
					}

					// Stop remote voice 
					VoiceInt->RemoveAllRemoteTalkers();
				}
			}
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpDestroySession::TriggerDelegates()
{
	CompletionDelegate.ExecuteIfBound(SessionName, bWasSuccessful);
	const IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnDestroySessionCompleteDelegates(SessionName, bWasSuccessful);
}

void FOnlineAsyncTaskMcpDestroySession::Initialize()
{
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	if (SessionIdStr == TEXT("INVALID"))
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	const FHttpRequestCompleteDelegate DestroyDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpDestroySession::DestroyInternetSession_HttpRequestComplete);

	const FString RequestURL = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->ExistingSessionUrl.Replace(TEXT("`id"), *SessionIdStr));
	const FString Verb = TEXT("DELETE");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, Verb, FString(), DestroyDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending DestroyInternetSession request. url=%s, sessionid=%s"), *RequestURL, *SessionIdStr);
	}
}

void FOnlineAsyncTaskMcpDestroySession::DestroyInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.DestroyInternetSession"));

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("DestroyInternetSession request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
		bWasSuccessful = true;
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("DestroySession request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpEndSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpEndSession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpEndSession::Finalize()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);
	if (Session)
	{
		if (Session->SessionState < EOnlineSessionState::Destroying)
		{
			Session->SessionState = EOnlineSessionState::Ended;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpEndSession::TriggerDelegates()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	if (SessionInt.IsValid())
	{
		SessionInt->TriggerOnEndSessionCompleteDelegates(SessionName, bWasSuccessful);
	}
}

void FOnlineAsyncTaskMcpEndSession::Initialize()
{
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	const FHttpRequestCompleteDelegate EndDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpEndSession::EndInternetSession_HttpRequestComplete);

	const FString RequestURL = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->EndSessionUrl.Replace(TEXT("`id"), *SessionIdStr));
	const FString Verb = TEXT("POST");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, Verb, FString(), EndDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending EndInternetSession request. url=%s"), *RequestURL);
	}
}

void FOnlineAsyncTaskMcpEndSession::EndInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	// Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.EndInternetSession"));

	check(bOwnsSession);
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("EndSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
		bWasSuccessful = true;
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("EndSession request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpFindFriendSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpFindFriendSession bWasSuccessful: %d"), bWasSuccessful);
}

void FOnlineAsyncTaskMcpFindFriendSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	if (bWasSuccessful)
	{
		if (SessionInt->CurrentSessionSearch.IsValid() && SessionInt->CurrentSessionSearch->SearchState == EOnlineAsyncTaskState::InProgress)
		{
			for (auto It = SearchResults.CreateConstIterator(); It; ++It)
			{
				TSharedPtr<FJsonObject> SearchResult = (*It)->AsObject();
				SessionInt->ParseSearchResult(SearchResult.ToSharedRef());
			}
			UE_LOG_ONLINE(Verbose, TEXT("Num Valid / Total Search Results %d / %d"), SessionInt->CurrentSessionSearch->SearchResults.Num(), SearchResults.Num());
			
			FString LatestDate;

			for (auto It = SessionInt->CurrentSessionSearch->SearchResults.CreateConstIterator(); It; ++It)
			{
				const FOnlineSessionSearchResult& Result = *It;

				if (Result.Session.SessionInfo.IsValid() && (Result.Session.SessionSettings.bShouldAdvertise || Result.Session.SessionSettings.bAllowJoinInProgress || Result.Session.SessionSettings.bAllowJoinViaPresence || Result.Session.SessionSettings.bAllowJoinViaPresenceFriendsOnly))
				{
					const FOnlineSessionInfoMcp* SessionInfo = static_cast<const FOnlineSessionInfoMcp*>(Result.Session.SessionInfo.Get());
					if (LatestDate.IsEmpty() || SessionInfo->LastUpdated > LatestDate)
					{
						LatestDate = SessionInfo->LastUpdated;
						BestSessionIdx = It.GetIndex();
					}
				}
				else
				{
					UE_LOG_ONLINE(Verbose, TEXT("Session %d invalid or not joinable"), It.GetIndex());
				}
			}
			
			UE_LOG_ONLINE(Verbose, TEXT("BestSessionIdx %d"), BestSessionIdx);
		}
		else
		{
			UE_LOG_ONLINE(Display, TEXT("No search in progress, find friend session request ignored."));
			bWasSuccessful = false;
		}
	}

	SearchSettings->SearchState = bWasSuccessful ? EOnlineAsyncTaskState::Done : EOnlineAsyncTaskState::Failed;

	if (SearchSettings->SearchResults.Num() > 0)
	{
		SearchSettings->SortSearchResults();
	}
	
	SessionInt->CurrentSessionSearch = nullptr;
}

void FOnlineAsyncTaskMcpFindFriendSession::TriggerDelegates()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	if (SearchResults.Num() > 0 && SearchResults.IsValidIndex(BestSessionIdx))
	{
		SessionInt->TriggerOnFindFriendSessionCompleteDelegates(SearchingPlayerNum, bWasSuccessful, SearchSettings->SearchResults[BestSessionIdx]);
	}
	else
	{
		FOnlineSessionSearchResult EmptyResult;
		SessionInt->TriggerOnFindFriendSessionCompleteDelegates(SearchingPlayerNum, bWasSuccessful, EmptyResult);
	}
}

void FOnlineAsyncTaskMcpFindFriendSession::Initialize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	const FHttpRequestCompleteDelegate FindFriendDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpFindFriendSession::FindFriendSession_HttpRequestComplete);

	const FString RequestURL = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->FindPlayerUrl.Replace(TEXT("`id"), *FriendId.ToString()));
	const FString Verb = TEXT("GET");

	bIsComplete = !SessionInt->QueueRequest(SearchingPlayerNum, RequestURL, Verb, FString(), FindFriendDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending FindFriendSession request. url=%s, friendid=%s"), *RequestURL, *FriendId.ToString());
	}
}

void FOnlineAsyncTaskMcpFindFriendSession::FindFriendSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.FindFriendSession"));
	FString ErrorStr;
	if (bSucceeded)
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		if (HttpResponse->GetResponseCode() > 206)
		{
			ErrorStr = FString::Printf(TEXT("Invalid response. code=%d error=%s"), HttpResponse->GetResponseCode(), *ResponseStr);
		}
		else
		{
			UE_LOG_ONLINE(Verbose, TEXT("FindFriendSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
			if (ResponseStr.IsEmpty())
			{
				bWasSuccessful = true;
			}
			else
			{
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
				if (FJsonSerializer::Deserialize(Reader, SearchResults))
				{
					bWasSuccessful = true;
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
				}
			}
		}
	}
	else
	{
		ErrorStr = TEXT("No response");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("FindFriendSession request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpFindSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpFindSession bWasSuccessful: %d"), bWasSuccessful);
}

void FOnlineAsyncTaskMcpFindSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	if (SessionInt->CurrentSessionSearch.IsValid() && SessionInt->CurrentSessionSearch->SearchState == EOnlineAsyncTaskState::InProgress && SessionInt->CurrentSessionSearch->PlatformHash == PlatformHash)
	{
		if (ensure(SearchSettings == SessionInt->CurrentSessionSearch))
		{
			if (bWasSuccessful)
			{
				for (auto It = SearchResults.CreateConstIterator(); It; ++It)
				{
					TSharedPtr<FJsonObject> SearchResult = (*It)->AsObject();
					SessionInt->ParseSearchResult(SearchResult.ToSharedRef());
				}
				UE_LOG_ONLINE(Verbose, TEXT("Num Valid / Total Search Results %d / %d"), SessionInt->CurrentSessionSearch->SearchResults.Num(), SearchResults.Num());
				SearchSettings->SortSearchResults();
			}

			SearchSettings->SearchState = bWasSuccessful ? EOnlineAsyncTaskState::Done : EOnlineAsyncTaskState::Failed;
		}
	}
	else
	{
		UE_LOG_ONLINE(Display, TEXT("Search cancelled, find session result ignored."));
		bWasSuccessful = false;
	}
	
	SessionInt->CurrentSessionSearch = nullptr;
}

void FOnlineAsyncTaskMcpFindSession::TriggerDelegates()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	if (SessionInt.IsValid())
	{
		SessionInt->TriggerOnFindSessionsCompleteDelegates(bWasSuccessful);
	}
}

void FOnlineAsyncTaskMcpFindSession::Initialize()
{
	const FHttpRequestCompleteDelegate FindSessionsDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpFindSession::FindInternetSession_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	const FString RequestURL = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->FindSessionsUrl);
	const FString Verb = TEXT("POST");

	bIsComplete = !SessionInt->QueueRequest(SearchingPlayerNum, RequestURL, Verb, JsonRequestStr, FindSessionsDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending FindInternetSession request. url=%s, json=%s"), *RequestURL, *FilterSessionRequestString(JsonRequestStr));
	}
}

void FOnlineAsyncTaskMcpFindSession::FindInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.FindInternetSession"));
	FString ErrorStr;
	if (bSucceeded)
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		if (HttpResponse->GetResponseCode() > 206)
		{
			ErrorStr = FString::Printf(TEXT("Invalid response. code=%d error=%s"), HttpResponse->GetResponseCode(), *ResponseStr);
		}
		else
		{
			UE_LOG_ONLINE(Verbose, TEXT("FindSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
			if (ResponseStr.IsEmpty())
			{
				bWasSuccessful = true;
			}
			else
			{
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
				if (FJsonSerializer::Deserialize(Reader, SearchResults))
				{
					bWasSuccessful = true;
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
				}
			}
		}
	}
	else
	{
		ErrorStr = TEXT("No response");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("FindSession request failed. %s"), *ErrorStr);
	}

	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpFindSingleSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpFindSingleSession bWasSuccessful: %d"), bWasSuccessful);
}

void FOnlineAsyncTaskMcpFindSingleSession::Finalize()
{
	FOnlineAsyncTaskBasic::Finalize();

	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	if (bWasSuccessful)
	{
		if (SessionInt->CurrentSessionSearch.IsValid() && SessionInt->CurrentSessionSearch->SearchState == EOnlineAsyncTaskState::InProgress)
		{
			const TSharedRef<FJsonObject> JsonObjectRef = SearchResult.ToSharedRef();
			SessionInt->ParseSearchResult(JsonObjectRef);
			if (SessionInt->CurrentSessionSearch->SearchResults.Num() > 0)
			{
				const FOnlineSessionSearchResult* Result = &SessionInt->CurrentSessionSearch->SearchResults[0];
				if (!Result->Session.SessionInfo.IsValid() || !Result->Session.SessionSettings.bAllowJoinInProgress && !Result->Session.SessionSettings.bAllowJoinViaPresence && !Result->Session.SessionSettings.bAllowJoinViaPresenceFriendsOnly)
				{
					UE_LOG_ONLINE(Verbose, TEXT("Single session result invalid or not joinable"));
					bWasSuccessful = false;
				}
			}
		}
		else
		{
			UE_LOG_ONLINE(Display, TEXT("No search in progress, find single session request ignored."));
			bWasSuccessful = false;
		}
	}

	SearchSettings->SearchState = bWasSuccessful ? EOnlineAsyncTaskState::Done : EOnlineAsyncTaskState::Failed;
	SessionInt->CurrentSessionSearch = nullptr;
}

void FOnlineAsyncTaskMcpFindSingleSession::TriggerDelegates()
{
	FOnlineAsyncTaskBasic::TriggerDelegates();

	if (SearchSettings->SearchResults.Num() > 0)
	{
		CompletionDelegate.ExecuteIfBound(SearchingUserNum, bWasSuccessful, SearchSettings->SearchResults[0]);
	}
	else
	{
		CompletionDelegate.ExecuteIfBound(SearchingUserNum, bWasSuccessful, FOnlineSessionSearchResult());
	}
}

void FOnlineAsyncTaskMcpFindSingleSession::Initialize()
{
	FOnlineAsyncTaskBasic::Initialize();

	const FHttpRequestCompleteDelegate FindDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpFindSingleSession::FindSingleSession_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	const FString RequestUrl = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->ExistingSessionUrl.Replace(TEXT("`id"), *SessionId.ToString()));
	const FString Verb = TEXT("GET");

	bIsComplete = !SessionInt->QueueRequest(SearchingUserNum, RequestUrl, Verb, FString(), FindDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending Find Single Session request. url=%s, sessionid=%s"), *RequestUrl, *SessionId.ToString());
	}
}

void FOnlineAsyncTaskMcpFindSingleSession::FindSingleSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.FindSingleSession"));
	FString ErrorStr;

	if (bSucceeded)
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		if (HttpResponse->GetResponseCode() > 206)
		{
			ErrorStr = FString::Printf(TEXT("Invalid response. code=%d error=%s"), HttpResponse->GetResponseCode(), *ResponseStr);
		}
		else
		{
			UE_LOG_ONLINE(Verbose, TEXT("FindSingleSession request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
			if (ResponseStr.IsEmpty())
			{
				bWasSuccessful = true;
			}
			else
			{
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
				if (FJsonSerializer::Deserialize(Reader, SearchResult))
				{
					bWasSuccessful = true;
				}
				else
				{
					ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
				}
			}
		}
	}
	else
	{
		ErrorStr = TEXT("No response");
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("FindSingleSession request failed. %s"), *ErrorStr);
	}

	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpInviteToSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpInviteToSession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpInviteToSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);

	if (!Session)
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpInviteToSession::TriggerDelegates()
{
	FOnlineAsyncTaskMcpSessionBased::TriggerDelegates();
}

void FOnlineAsyncTaskMcpInviteToSession::Initialize()
{
	const FHttpRequestCompleteDelegate InviteDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpInviteToSession::InviteToSession_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	if (SessionInt.IsValid())
	{
		FString JsonRequestStr;
		FOnlineJsonSerializerWriter JsonWriter(TJsonWriterFactory<>::Create(&JsonRequestStr));
		JsonWriter.SerializeArray(Invitees);

		const FString RequestUrl = SessionInt->GetBaseUrl() + SessionInt->InviteSessionUrl.Replace(TEXT("`id"), *SessionIdStr);
		const FString Verb = TEXT("POST");

		bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestUrl, Verb, JsonRequestStr, InviteDelegate);

		if (!bIsComplete)
		{
			UE_LOG_ONLINE(Log, TEXT("Sending InviteToSession request. url=%s json=%s"), *RequestUrl, *FilterSessionResponseString(JsonRequestStr));
		}
	}
	else
	{
		bIsComplete = true;
	}
}

void FOnlineAsyncTaskMcpInviteToSession::InviteToSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	check(!bOwnsSession);
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("InviteSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
		bWasSuccessful = true;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Send invite request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpJoinSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpJoinSession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpJoinSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);

	if (Session)
	{
		if (bWasSuccessful)
		{
			SessionInt->RegisterLocalPlayers(Session);
			Session->SessionState = EOnlineSessionState::Pending;
		}
		else
		{
			SessionInt->RemoveNamedSession(SessionName);
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpJoinSession::TriggerDelegates()
{
	const IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnJoinSessionCompleteDelegates(SessionName, bWasSuccessful ? EOnJoinSessionCompleteResult::Success : EOnJoinSessionCompleteResult::UnknownError);
}

void FOnlineAsyncTaskMcpJoinSession::Initialize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	const FHttpRequestCompleteDelegate JoinDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpJoinSession::JoinInternetSession_HttpRequestComplete);

	const FString RequestURL = SessionInt->GetBaseUrl() + SessionInt->JoinSessionUrl.Replace(TEXT("`id"), *SessionIdStr).Replace(TEXT("`accountId"), *AccountId);
	const FString Verb = TEXT("POST");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, Verb, FString(), JoinDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending JoinInternetSession request. url=%s"), *RequestURL);
	}
}

void FOnlineAsyncTaskMcpJoinSession::JoinInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	check(!bOwnsSession);
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("JoinSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
		bWasSuccessful = true;
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("JoinSession request failed. %s"), *ErrorStr);
	}

	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpStartSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpStartSession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpStartSession::Finalize()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);
	if (Session)
	{
		if (bWasSuccessful)
		{
			Session->SessionState = EOnlineSessionState::InProgress;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpStartSession::TriggerDelegates()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnStartSessionCompleteDelegates(SessionName, bWasSuccessful);
}

void FOnlineAsyncTaskMcpStartSession::Initialize()
{
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	const FHttpRequestCompleteDelegate StartDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpStartSession::StartInternetSession_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	const FString RequestUrl = SessionInt->GetBaseUrl() + SessionInt->StartSessionUrl.Replace(TEXT("`id"), *SessionIdStr);
	const FString Verb = TEXT("POST");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestUrl, Verb, FString(), StartDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending StartInternetSession request. url=%s"), *RequestUrl);
	}
}

void FOnlineAsyncTaskMcpStartSession::StartInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	check(bOwnsSession);

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("StartSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));
		bWasSuccessful = true;
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("StartSession request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpUpdateSession::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpUpdateSession %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpUpdateSession::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSession* Session = SessionInt->GetNamedSession(SessionName);

	if (Session)
	{
		if (bWasSuccessful && bOwnsSession)
		{
			const TSharedRef<FJsonObject> JsonObjectRef = JsonObject.ToSharedRef();
			ReadSessionForConnectionCounts(Subsystem->GetInstanceName(), JsonObjectRef, Session, bOwnsSession);
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpUpdateSession::TriggerDelegates()
{
	const IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnUpdateSessionCompleteDelegates(SessionName, bWasSuccessful);
	FOnlineAsyncTaskMcpSessionBased::TriggerDelegates();
}

void FOnlineAsyncTaskMcpUpdateSession::Initialize()
{
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	const FHttpRequestCompleteDelegate UpdateDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpUpdateSession::UpdateInternetSession_HttpRequestComplete);

	const FString RequestUrl = FString::Printf(TEXT("%s%s"), *SessionInt->GetBaseUrl(), *SessionInt->ExistingSessionUrl.Replace(TEXT("`id"), *SessionIdStr));
	const FString Verb = TEXT("PUT");

	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestUrl, Verb, JsonRequestStr, UpdateDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending UpdateInternetSession request. url=%s, json=%s"), *RequestUrl, *FilterSessionRequestString(JsonRequestStr));
	}
}

void FOnlineAsyncTaskMcpUpdateSession::UpdateInternetSession_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.UpdateInternetSession"));

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("UpdateSessionUrl request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));

		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			bWasSuccessful = true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("UpdateSession request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpUpdateSessionHeartbeat::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpRegisterPlayers bWasSuccessful: %d Session: %s"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpUpdateSessionHeartbeat::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)SessionInt->GetNamedSession(SessionName);
	if (Session)
	{
		if (bWasSuccessful)
		{
			Session->NumHeartbeatFailures = 0;
		}
		else
		{
			Session->NumHeartbeatFailures++;
		}
		Session->LastHeartbeat = FPlatformTime::Seconds() + FNamedOnlineSessionMcp::HeartbeatInterval - FMath::Max(Session->NumHeartbeatFailures * 5.0, 30.0);;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpUpdateSessionHeartbeat::Initialize()
{
	FHttpRequestCompleteDelegate UpdateDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpUpdateSessionHeartbeat::UpdateInternetSessionHeartbeat_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	const FString RequestURL = SessionInt->GetBaseUrl() + SessionInt->ExistingSessionHeartbeatUrl.Replace(TEXT("`id"), *SessionIdStr);
	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, TEXT("POST"), FString(), UpdateDelegate);
	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Verbose, TEXT("Sending UpdateInternetSession session heartbeat."));
	}
}

void FOnlineAsyncTaskMcpUpdateSessionHeartbeat::UpdateInternetSessionHeartbeat_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		bWasSuccessful = true;
	}

	if (!bWasSuccessful || !ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("UpdateSessionHeartbeatUrl request failed. url=%s error=%s"), *HttpRequest->GetURL(), *ErrorStr);
	}

	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpRegisterPlayers::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpRegisterPlayers %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpRegisterPlayers::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)SessionInt->GetNamedSession(SessionName);

	if (Session)
	{
		if (bWasSuccessful)
		{
			Session->NumPendingAddRegistrants -= PlayersList.Num();
			if (bOwnsSession)
			{
				check(JsonObject.IsValid());
				TSharedRef<FJsonObject> JsonObjectRef = JsonObject.ToSharedRef();
				ReadSessionForConnectionCounts(Subsystem->GetInstanceName(), JsonObjectRef, Session, bOwnsSession);
			}
		}
		else
		{
			for (const TSharedRef<const FUniqueNetId>& PlayerId : PlayersList)
			{
				const FUniqueNetIdMatcher Matcher(*PlayerId);
				int Idx = Session->RegisteredPlayers.IndexOfByPredicate(Matcher);
				if (Idx != INDEX_NONE)
				{
					Session->RegisteredPlayers.RemoveAtSwap(Idx);
					SessionInt->UnregisterVoice(*PlayerId);
				}
			}
			Session->NumPendingAddRegistrants -= PlayersList.Num();
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpRegisterPlayers::TriggerDelegates()
{
	FOnlineAsyncTaskMcpSessionBased::TriggerDelegates();
	Subsystem->GetSessionInterface()->TriggerOnRegisterPlayersCompleteDelegates(SessionName, PlayersList, bWasSuccessful);
}

void FOnlineAsyncTaskMcpRegisterPlayers::Initialize()
{
	bIsComplete = true;
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		return;
	}

	FHttpRequestCompleteDelegate RegisterPlayerDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpRegisterPlayers::RegisterPlayers_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	TArray<FString> DummyPlayers;
	TArray<FString> SerializedPlayers;

	for (const TSharedRef<const FUniqueNetId>& PlayerId : PlayersList)
	{
		SerializedPlayers.Add(PlayerId->ToString());
	}

	FString JsonRequestStr;
	if (bWasInvited)
	{
		JsonRequestStr = SerializeRegisterPlayers(DummyPlayers, SerializedPlayers);
	}
	else
	{
		JsonRequestStr = SerializeRegisterPlayers(SerializedPlayers, DummyPlayers);
	}

	const FString RequestURL = SessionInt->GetBaseUrl() + SessionInt->RegisterPlayerUrl.Replace(TEXT("`id"), *SessionIdStr);
	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, TEXT("POST"), JsonRequestStr, RegisterPlayerDelegate);
	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending RegisterPlayers request. url=%s, json=%s"), *RequestURL, *FilterSessionRequestString(JsonRequestStr));
	}
}

EOnlineServerConnectionStatus::Type FOnlineAsyncTaskMcpRegisterPlayers::HandleBadRequest(const FMcpQueryResult& Result)
{
	if (Result.ErrorCode == TEXT("errors.com.epicgames.modules.matchmaking.too_few_players"))
	{
		bWasSuccessful = false;
	}
	return EOnlineServerConnectionStatus::Normal;
}

void FOnlineAsyncTaskMcpRegisterPlayers::RegisterPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.RegisterPlayers"));

	check(bOwnsSession);

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("RegisterPlayers request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));

		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid() && JsonObject->HasField(TEXT("publicPlayers")) && JsonObject->HasField(TEXT("privatePlayers")))
		{
			bWasSuccessful = true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RegisterPlayers request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}

FString FOnlineAsyncTaskMcpUnregisterPlayers::ToString() const
{
	return FString::Printf(TEXT("FOnlineAsyncTaskMcpUnregisterPlayers %s bWasSuccessful: %d Session: %s"), bOwnsSession ? TEXT("") : TEXT("[client]"), bWasSuccessful, *SessionName.ToString());
}

void FOnlineAsyncTaskMcpUnregisterPlayers::Finalize()
{
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();
	FNamedOnlineSessionMcp* Session = (FNamedOnlineSessionMcp*)SessionInt->GetNamedSession(SessionName);

	if (Session)
	{
		if (bWasSuccessful)
		{
			Session->NumPendingRemoveRegistrants -= PlayersList.Num();
			if (bOwnsSession)
			{
				check(JsonObject.IsValid());
				TSharedRef<FJsonObject> JsonObjectRef = JsonObject.ToSharedRef();
				ReadSessionForConnectionCounts(Subsystem->GetInstanceName(), JsonObjectRef, Session, bOwnsSession);
			}
		}
		else
		{
			Session->NumPendingRemoveRegistrants -= PlayersList.Num();
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to find session = %s"), *SessionName.ToString());
		bWasSuccessful = false;
	}
	
	FOnlineAsyncTaskMcpSessionBased::Finalize();
}

void FOnlineAsyncTaskMcpUnregisterPlayers::TriggerDelegates()
{
	IOnlineSessionPtr SessionInt = Subsystem->GetSessionInterface();
	SessionInt->TriggerOnUnregisterPlayersCompleteDelegates(SessionName, PlayersList, bWasSuccessful);
}

void FOnlineAsyncTaskMcpUnregisterPlayers::Initialize()
{
	if (!bOwnsSession)
	{
		bWasSuccessful = true;
		bIsComplete = true;
		return;
	}

	FHttpRequestCompleteDelegate UnregisterPlayerDelegate = FHttpRequestCompleteDelegate::CreateRaw(this, &FOnlineAsyncTaskMcpUnregisterPlayers::UnregisterPlayers_HttpRequestComplete);
	const FOnlineSessionMcpPtr SessionInt = Subsystem->GetMcpSessionService();

	FJsonSerializableArray SerializedPlayers;
	for (const TSharedRef<const FUniqueNetId>& PlayerId : PlayersList)
	{
		SerializedPlayers.Add(PlayerId->ToString());
	}

	FString JsonRequestStr = SerializeUnregisterPlayers(SerializedPlayers);
	FString RequestURL = SessionInt->GetBaseUrl() + SessionInt->RegisterPlayerUrl.Replace(TEXT("`id"), *SessionIdStr);
	bIsComplete = !SessionInt->QueueRequest(HostingPlayerNum, RequestURL, TEXT("DELETE"), JsonRequestStr, UnregisterPlayerDelegate);

	if (!bIsComplete)
	{
		UE_LOG_ONLINE(Log, TEXT("Sending UnregisterPlayers request. url=%s, json=%s"), *RequestURL, *FilterSessionRequestString(JsonRequestStr));
	}
}

void FOnlineAsyncTaskMcpUnregisterPlayers::UnregisterPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	Subsystem->TrackRequest(HttpRequest, TEXT("OnlineSession.UnregisterPlayers"));

	check(bOwnsSession);

	FString ErrorStr;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, ErrorStr))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("UnregisterPlayers request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *FilterSessionResponseString(ResponseStr));

		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			bWasSuccessful = true;
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("UnregisterPlayers request failed. %s"), *ErrorStr);
	}
	bIsComplete = true;
}
