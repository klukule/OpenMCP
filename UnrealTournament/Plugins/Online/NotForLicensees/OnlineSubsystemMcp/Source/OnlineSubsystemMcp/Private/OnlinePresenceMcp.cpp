#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlinePresenceMcp.h"

void FOnlineUserPresenceMcp::Update(const FXmppUserPresence& InXmppPresence, const FOnlineSubsystemMcp* McpSubsystem)
{
	Reset();
	XmppPresence = InXmppPresence;
	bIsOnline = true;
	switch (XmppPresence.Status)
	{
	case EXmppPresenceStatus::Online:
		Status.State = EOnlinePresenceState::Online;
		break;
	case EXmppPresenceStatus::Offline:
		Status.State = EOnlinePresenceState::Offline;
		bIsOnline = false;
		break;
	case EXmppPresenceStatus::Away:
		Status.State = EOnlinePresenceState::Away;
		break;
	case EXmppPresenceStatus::ExtendedAway:
		Status.State = EOnlinePresenceState::ExtendedAway;
		break;
	case EXmppPresenceStatus::DoNotDisturb:
		Status.State = EOnlinePresenceState::DoNotDisturb;
		break;
	case EXmppPresenceStatus::Chat:
		Status.State = EOnlinePresenceState::Chat;
		break;
	default:
		UE_LOG_ONLINE(Error, TEXT("Encountered unknown xmpp presence state, setting to offline"));
		Status.State = EOnlinePresenceState::Offline;
		break;
	}

	bIsPlayingThisGame = XmppPresence.AppId == McpSubsystem->GetAppId();

	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(XmppPresence.StatusStr);

	if (!FJsonSerializer::Deserialize(JsonReader, JsonObject) || !JsonObject.IsValid())
	{
		Status.StatusStr = XmppPresence.StatusStr;
	}
	else
	{
		JsonObject->TryGetStringField(TEXT("Status"), Status.StatusStr);

		if (JsonObject->HasField(TEXT("bIsPlaying"))) bIsPlaying = JsonObject->GetBoolField(TEXT("bIsPlaying"));
		if (JsonObject->HasField(TEXT("bIsJoinable"))) bIsJoinable = JsonObject->GetBoolField(TEXT("bIsJoinable"));
		if (JsonObject->HasField(TEXT("bHasVoiceSupport"))) bHasVoiceSupport = JsonObject->GetBoolField(TEXT("bHasVoiceSupport"));

		FString SessionIdString;;
		if (JsonObject->TryGetStringField(TEXT("SessionId"), SessionIdString) && !SessionIdString.IsEmpty())
		{
			SessionId = MakeShared<FUniqueNetIdString>(SessionIdString);
		}
		else
		{
			SessionId = nullptr;
		}

		if (JsonObject->HasField(TEXT("Properties")))
		{
			Status.Properties.Empty();
			const TArray<TSharedPtr<FJsonValue>> JsonProperties = JsonObject->GetArrayField(TEXT("Properties"));
			for (TArray<TSharedPtr<FJsonValue>>::TConstIterator It(JsonProperties); It; ++It)
			{
				if ((*It)->Type == EJson::Object)
				{
					TSharedPtr<FJsonObject> JsonProperty = (*It)->AsObject();
					FString PropertyName;
					if (JsonProperty->TryGetStringField(TEXT("Name"), PropertyName) && !PropertyName.IsEmpty())
					{
						FVariantData PropertyData;
						if (PropertyData.FromJson(JsonProperty.ToSharedRef()))
						{
							Status.Properties.Add(PropertyName, PropertyData);
						}
					}
				}
			}
		}
	}

	Status.Properties.Add(DefaultAppIdKey, FVariantData(XmppPresence.AppId));
	Status.Properties.Add(DefaultPlatformKey, FVariantData(XmppPresence.Platform));
	Status.Properties.Add(PresenceResourceKey, FVariantData(XmppPresence.UserJid.Resource));
}

void FOnlineUserPresenceMcp::UpdateOnlineState(const EXmppLoginStatus::Type NewOnlineState)
{
	if (NewOnlineState == EXmppLoginStatus::LoggedIn)
	{
		bIsOnline = true;
		Status.State = EOnlinePresenceState::Online;
	}
	else if (NewOnlineState == EXmppLoginStatus::LoggedOut)
	{
		bIsOnline = false;
		Status.State = EOnlinePresenceState::Offline;
	}
}

FOnlinePresenceMcp::FOnlinePresenceMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlinePresenceMcp"))
{
}

void FOnlinePresenceMcp::SetPresence(const FUniqueNetId& User, const FOnlineUserPresenceStatus& Status, const FOnPresenceTaskCompleteDelegate& Delegate)
{
	const TSharedPtr<IXmppConnection> Connection = McpSubsystem->GetXmppConnection(User);
	bool bHasValidConnection;
	if (!Connection.IsValid() || Connection->GetLoginStatus() == EXmppLoginStatus::LoggedOut)
	{
		bHasValidConnection = false;

		if (Status.State != EOnlinePresenceState::Offline)
		{
			McpSubsystem->GetMcpIdentityService()->LoginXmpp(User);
			Delegate.ExecuteIfBound(User, true);
			return;
		}
	}
	else
	{
		bHasValidConnection = true;
	}

	const TSharedRef<FOnlineUserPresenceMcp>* UserPresence = CachedPresence.Find(User.ToString());
	if (!UserPresence)
	{
		UserPresence = &CachedPresence.Add(User.ToString(), MakeShared<FOnlineUserPresenceMcp>());
	}

	(*UserPresence)->Status = Status;

	if (Connection.IsValid() && Connection->Presence().IsValid())
	{
		FXmppUserPresence CurrentPresence = Connection->Presence()->GetPresence();
		FXmppUserPresence Presence = CurrentPresence;

		CurrentPresence.bIsAvailable = true;
		(*UserPresence)->bIsOnline = true;
		switch ((*UserPresence)->Status.State)
		{
		case EOnlinePresenceState::Online:
			CurrentPresence.Status = EXmppPresenceStatus::Online;
			break;
		case EOnlinePresenceState::Offline:
			CurrentPresence.Status = EXmppPresenceStatus::Offline;
			CurrentPresence.bIsAvailable = false;
			(*UserPresence)->bIsOnline = false;
			break;
		case EOnlinePresenceState::Away:
			CurrentPresence.Status = EXmppPresenceStatus::Away;
			break;
		case EOnlinePresenceState::ExtendedAway:
			CurrentPresence.Status = EXmppPresenceStatus::ExtendedAway;
			break;
		case EOnlinePresenceState::DoNotDisturb:
			CurrentPresence.Status = EXmppPresenceStatus::DoNotDisturb;
			break;
		case EOnlinePresenceState::Chat:
			CurrentPresence.Status = EXmppPresenceStatus::Chat;
			break;
		}


		IOnlineSessionPtr SessionInt = McpSubsystem->GetSessionInterface();
		FString UserSessionId;
		bool bIsJoinable = false;
		bool bIsPlaying = false;
		if (SessionInt.IsValid())
		{
			FNamedOnlineSession* OnlineSession = SessionInt->GetNamedSession(GameSessionName);
			if (OnlineSession)
			{
				if (OnlineSession->SessionState > EOnlineSessionState::Creating && OnlineSession->SessionState != EOnlineSessionState::Destroying)
				{
					bool bAdvertisePlayerSession = false;
					bool bAllowJoinViaPresenceFriendsOnly = false;
					bool bAllowInvites = false;
					bool bWhatever = false;
					if (OnlineSession->SessionSettings.bAllowJoinInProgress || OnlineSession->SessionState >= EOnlineSessionState::Ending)
					{
						bAdvertisePlayerSession = OnlineSession->SessionSettings.bShouldAdvertise || OnlineSession->SessionSettings.bAllowJoinViaPresence;
						bAllowJoinViaPresenceFriendsOnly = OnlineSession->SessionSettings.bAllowJoinViaPresenceFriendsOnly;
						bAllowInvites = OnlineSession->SessionSettings.bAllowInvites;
						bWhatever = !bAdvertisePlayerSession && !bAllowJoinViaPresenceFriendsOnly && OnlineSession->SessionSettings.bAllowInvites;
					}

					if (OnlineSession->SessionInfo.IsValid())
					{
						bIsPlaying = true;
						UserSessionId = OnlineSession->SessionInfo->GetSessionId().ToString();
						bIsJoinable = (bAdvertisePlayerSession || bAllowJoinViaPresenceFriendsOnly) && !bWhatever && bAllowInvites;
					}
				}
			}
		}

		const IOnlineVoicePtr VoiceInt = McpSubsystem->GetVoiceInterface();
		bool bHasVoiceSupport = bHasVoiceSupport = VoiceInt.IsValid() && VoiceInt->IsHeadsetPresent(0);

		TSharedPtr<FJsonObject> JsonObject = MakeShared<FJsonObject>();
		JsonObject->SetStringField(TEXT("Status"), Status.StatusStr);
		JsonObject->SetBoolField(TEXT("bIsPlaying"), bIsPlaying);
		JsonObject->SetBoolField(TEXT("bIsJoinable"), bIsJoinable);
		JsonObject->SetBoolField(TEXT("bHasVoiceSupport"), bHasVoiceSupport);
		JsonObject->SetStringField(TEXT("SessionId"), UserSessionId);

		TArray<TSharedPtr<FJsonValue>> JsonProperties;
		for (const TPair<FString, FVariantData>& Property : Status.Properties)
		{
			// Skip properties that are part of  the resource string
			if (Property.Key == DefaultAppIdKey || Property.Key == DefaultPlatformKey || Property.Key == PresenceResourceKey) continue;

			TSharedPtr<FJsonObject> PropertyJson = Property.Value.ToJson();
			PropertyJson->SetStringField(TEXT("Name"), Property.Key);
			JsonProperties.Add(MakeShared<FJsonValueObject>(PropertyJson));
		}
		JsonObject->SetArrayField(TEXT("Properties"), JsonProperties);

		TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&CurrentPresence.StatusStr);
		FJsonSerializer::Serialize(JsonObject.ToSharedRef(), JsonWriter);

		if (Presence != CurrentPresence)
		{
			bool bPresenceSent = Connection->Presence()->UpdatePresence(CurrentPresence);
			if (bPresenceSent)
			{
				TriggerOnPresenceReceivedDelegates(User, (*UserPresence));
			}
		}
	}

	Delegate.ExecuteIfBound(User, true);

	if (bHasValidConnection && Status.State == EOnlinePresenceState::Offline)
	{
		McpSubsystem->GetMcpIdentityService()->LogoutXmpp(User);
	}
}

void FOnlinePresenceMcp::QueryPresence(const FUniqueNetId& User, const FOnPresenceTaskCompleteDelegate& Delegate)
{
	const TSharedPtr<IXmppConnection> Connection = McpSubsystem->GetXmppConnection(User);
	if (Connection.IsValid())
	{
		Connection->Presence()->QueryPresence(User.ToString());
	}
	Delegate.ExecuteIfBound(User, true);
}

EOnlineCachedResult::Type FOnlinePresenceMcp::GetCachedPresence(const FUniqueNetId& User, TSharedPtr<FOnlineUserPresence>& OutPresence)
{
	TSharedRef<FOnlineUserPresenceMcp>* Found = CachedPresence.Find(User.ToString());
	if (Found)
	{
		OutPresence = *Found;
		return EOnlineCachedResult::Success;
	}
	OutPresence = nullptr;
	return EOnlineCachedResult::NotFound;
}

EOnlineCachedResult::Type FOnlinePresenceMcp::GetCachedPresenceForApp(const FUniqueNetId& LocalUserId, const FUniqueNetId& User, const FString& AppId, TSharedPtr<FOnlineUserPresence>& OutPresence)
{
	const TSharedPtr<IXmppConnection> Connection = McpSubsystem->GetXmppConnection(LocalUserId);
	if (!Connection.IsValid())
	{
		return EOnlineCachedResult::NotFound;
	}

	TArray<TSharedPtr<FXmppUserPresence>> XmppPresenceEntries = Connection->Presence()->GetRosterPresence(User.ToString());
	TSharedPtr<FXmppUserPresence> FoundPresence;
	for (const TSharedPtr<FXmppUserPresence>& Presence : XmppPresenceEntries)
	{
		if (Presence.IsValid() && Presence->bIsAvailable)
		{
			if (Presence->AppId == AppId)
			{
				FoundPresence = Presence;
				break;
			}
		}
	}

	if (FoundPresence.IsValid())
	{
		const TSharedRef<FOnlineUserPresenceMcp> OutPresenceMcp = MakeShared<FOnlineUserPresenceMcp>();
		OutPresenceMcp->Update(*FoundPresence, McpSubsystem);
		OutPresence = OutPresenceMcp;
		return EOnlineCachedResult::Success;
	}

	return EOnlineCachedResult::NotFound;
}

void FOnlinePresenceMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlinePresenceMcp::HandleXmppConnectionCreated"));

	if (Connection->Presence().IsValid())
	{
		OnXmppPresenceReceivedDelegateHandle = Connection->Presence()->OnReceivePresence().AddThreadSafeSP(this, &FOnlinePresenceMcp::OnXmppPresenceReceived);
	}

	OnXmppLoginChangedDelegateHandle = Connection->OnLoginChanged().AddThreadSafeSP(this, &FOnlinePresenceMcp::OnXmppLoginChanged);
	OnXmppLoginCompleteDelegateHandle = Connection->OnLoginComplete().AddThreadSafeSP(this, &FOnlinePresenceMcp::OnXmppLoginComplete);
}

void FOnlinePresenceMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlinePresenceMcp::HandleXmppConnectionRemoved"));

	if (Connection->Presence().IsValid())
	{
		Connection->Presence()->OnReceivePresence().Remove(OnXmppPresenceReceivedDelegateHandle);
	}

	Connection->OnLoginChanged().Remove(OnXmppLoginChangedDelegateHandle);
	Connection->OnLoginComplete().Remove(OnXmppLoginCompleteDelegateHandle);
}

void FOnlinePresenceMcp::HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus)
{
	if (LoginStatus == ELoginStatus::NotLoggedIn)
	{
		CachedPresence.Empty();
	}
}

void FOnlinePresenceMcp::OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginStatus)
{
	const TSharedRef<FOnlineUserPresenceMcp>* Presence = CachedPresence.Find(UserJid.Id);
	if (!Presence) Presence = &CachedPresence.Add(UserJid.Id, MakeShared<FOnlineUserPresenceMcp>());

	const FUniqueNetIdString UserId(UserJid.Id);

	(*Presence)->UpdateOnlineState(LoginStatus);
	if (LoginStatus == EXmppLoginStatus::LoggedIn)
	{
		SetPresence(UserId, (*Presence)->Status);
	}
	else
	{
		for (auto It = CachedPresence.CreateIterator(); It; ++It)
		{
			if (It.Key() != UserJid.Id)
			{
				TSharedRef<FOnlineUserPresenceMcp>& OtherPresence = It.Value();
				OtherPresence->UpdateOnlineState(LoginStatus);
				TriggerOnPresenceReceivedDelegates(FUniqueNetIdString(It.Key()), OtherPresence);
				It.RemoveCurrent();
			}
		}

		SetPresence(UserId, (*Presence)->Status);
	}
}

void FOnlinePresenceMcp::OnXmppLoginComplete(const FXmppUserJid& UserJid, bool bWasSuccessful, const FString& Error)
{
	// Empty
}

void FOnlinePresenceMcp::OnXmppPresenceReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppUserPresence>& Presence)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlinePresenceMcp::OnXmppPresenceReceived from=%s [%s] [%s] [%s]"), *UserJid.GetFullPath(), EXmppPresenceStatus::ToString(Presence->Status), *Presence->SentTime.ToString(), *Presence->StatusStr);

	FXmppUserJid UserJid_FromConnection = Connection->GetUserJid();

	// Special case for current user
	if (UserJid.Id == UserJid_FromConnection.Id)
	{
		// Ignore different connections of current user
		if (Connection->GetUserJid().Resource != UserJid.Resource)
		{
			return;
		}
	}


	TArray<TSharedPtr<FXmppUserPresence>> XmppPresenceEntries = Connection->Presence()->GetRosterPresence(UserJid.Id);
	TArray<TSharedPtr<FXmppUserPresence>> PresenceArrayEntries;
	TSharedPtr<FXmppUserPresence> BestPresence = nullptr;

	for (TSharedPtr<FXmppUserPresence>& XmppPresenceEntry : XmppPresenceEntries)
	{
		if (!XmppPresenceEntry.IsValid() || !XmppPresenceEntry->bIsAvailable || XmppPresenceEntry->Status == EXmppPresenceStatus::Offline) // OR ExtendedAway (decomp logic evaluates for both)
		{
			continue;
		}

		if (!BestPresence.IsValid() || XmppPresenceEntry->SentTime > BestPresence->SentTime)
		{
			BestPresence = XmppPresenceEntry;
		}

		PresenceArrayEntries.Add(BestPresence);
	}

	if (!BestPresence.IsValid())
	{
		BestPresence = Presence;
	}

	const TSharedRef<FOnlineUserPresenceMcp>* OnlinePresence = CachedPresence.Find(UserJid.Id);
	if (OnlinePresence)
	{
		(*OnlinePresence)->Update(*BestPresence, McpSubsystem);
	}
	else
	{
		OnlinePresence = &CachedPresence.Add(UserJid.Id, MakeShared<FOnlineUserPresenceMcp>());
		(*OnlinePresence)->Update(*BestPresence, McpSubsystem);
	}

	TArray<TSharedRef<FOnlineUserPresence>> PresenceArray;
	for (const TSharedPtr<FXmppUserPresence>& Entry : PresenceArrayEntries)
	{
		if (Entry.IsValid())
		{
			TSharedRef<FOnlineUserPresenceMcp> PresenceEntry = MakeShared<FOnlineUserPresenceMcp>();
			PresenceEntry->Update(*Entry, McpSubsystem);
			PresenceArray.Add(PresenceEntry);
		}
	}

	TriggerOnPresenceArrayUpdatedDelegates(FUniqueNetIdString(UserJid.Id), PresenceArray);
	TriggerOnPresenceReceivedDelegates(FUniqueNetIdString(UserJid.Id), *OnlinePresence);
}
