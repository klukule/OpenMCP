#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineSessionJsonMcp.h"

#include "OnlineSubsystemUtils.h"
#include "SocketSubsystem.h"

FString ToMcpCompareOp(EOnlineComparisonOp::Type InComparisonOp)
{
	switch (InComparisonOp)
	{
	case EOnlineComparisonOp::NotEquals:
		return TEXT("NOT_EQUAL");
	case EOnlineComparisonOp::GreaterThan:
		return TEXT("GREATER_THAN");
	case EOnlineComparisonOp::GreaterThanEquals:
		return TEXT("GREATER_THAN_OR_EQUAL");
	case EOnlineComparisonOp::LessThan:
		return TEXT("LESS_THAN");
	case EOnlineComparisonOp::LessThanEquals:
		return TEXT("LESS_THAN_OR_EQUAL");
	case EOnlineComparisonOp::Near:
		return TEXT("DISTANCE");
	case EOnlineComparisonOp::In:
		return TEXT("IN");
	case EOnlineComparisonOp::NotIn:
		return TEXT("NOT_IN");
	default:
		return TEXT("EQUAL");
	}
}

bool SessionKeyToMcpKey(const FString& Key, const FVariantData& Data, FString& KeyStr)
{
	switch (Data.GetType())
	{
	case EOnlineKeyValuePairDataType::Int32:
		KeyStr = FString::Printf(TEXT("%s_i"), *Key);
		break;
	case EOnlineKeyValuePairDataType::String:
		KeyStr = FString::Printf(TEXT("%s_s"), *Key);
		break;
	case EOnlineKeyValuePairDataType::Float:
		KeyStr = FString::Printf(TEXT("%s_f"), *Key);
		break;
	case EOnlineKeyValuePairDataType::Bool:
		KeyStr = FString::Printf(TEXT("%s_b"), *Key);
		break;
	default:
		return false;
	}

	return true;
}

void ReadSessionSettings(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSessionSettings* SessionSettings)
{
	const TSharedPtr<FJsonObject>* Attributes;
	bool bValid = true;

	bValid &= JsonObject->TryGetNumberField(TEXT("maxPublicPlayers"), SessionSettings->NumPublicConnections);
	bValid &= JsonObject->TryGetNumberField(TEXT("maxPrivatePlayers"), SessionSettings->NumPrivateConnections);
	bValid &= JsonObject->TryGetBoolField(TEXT("shouldAdvertise"), SessionSettings->bShouldAdvertise);
	bValid &= JsonObject->TryGetBoolField(TEXT("allowJoinInProgress"), SessionSettings->bAllowJoinInProgress);
	bValid &= JsonObject->TryGetBoolField(TEXT("isDedicated"), SessionSettings->bIsDedicated);
	bValid &= JsonObject->TryGetBoolField(TEXT("usesStats"), SessionSettings->bUsesStats);
	bValid &= JsonObject->TryGetBoolField(TEXT("allowInvites"), SessionSettings->bAllowInvites);
	bValid &= JsonObject->TryGetBoolField(TEXT("usesPresence"), SessionSettings->bUsesPresence);
	bValid &= JsonObject->TryGetBoolField(TEXT("allowJoinViaPresence"), SessionSettings->bAllowJoinViaPresence);
	bValid &= JsonObject->TryGetBoolField(TEXT("allowJoinViaPresenceFriendsOnly"), SessionSettings->bAllowJoinViaPresenceFriendsOnly);
	bValid &= JsonObject->TryGetNumberField(TEXT("buildUniqueId"), SessionSettings->BuildUniqueId);
	bValid &= JsonObject->TryGetObjectField(TEXT("attributes"), Attributes);

	for (auto KeyValueIt = (*Attributes)->Values.CreateConstIterator(); KeyValueIt; ++KeyValueIt)
	{
		ReadSessionSetting(InstanceName, KeyValueIt->Key, *Attributes, SessionSettings);
	}

	if (!bValid)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to read session settings!"));
	}
}

bool ReadSessionSetting(FName InstanceName, const FString& McpKey, const TSharedPtr<FJsonObject>& JsonMap, FOnlineSessionSettings* SessionSettings)
{
	if (JsonMap->HasField(McpKey) && !McpKey.IsEmpty())
	{
		int32 TypeIndex;
		if (McpKey.FindLastChar('_', TypeIndex))
		{
			const TCHAR Type = McpKey[TypeIndex + 1];
			const FName Key = FName(*McpKey.Left(TypeIndex));
			
			switch (Type)
			{
			case 'b':
				SessionSettings->Set<bool>(Key, JsonMap->GetBoolField(McpKey), EOnlineDataAdvertisementType::ViaOnlineService);
				return true;
			case 'f':
				SessionSettings->Set<float>(Key, JsonMap->GetNumberField(McpKey), EOnlineDataAdvertisementType::ViaOnlineService);
				return true;
			case 'i':
				SessionSettings->Set<int32>(Key, JsonMap->GetNumberField(McpKey), EOnlineDataAdvertisementType::ViaOnlineService);
				return true;
			case 's':
				SessionSettings->Set<FString>(Key, JsonMap->GetStringField(McpKey), EOnlineDataAdvertisementType::ViaOnlineService);
				return true;
			}
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("Failed to parse setting from key %s"), *McpKey);
	return false;
}

int32 GetAndCompareServerPort(FName InstanceName, const TSharedPtr<FJsonObject>& JsonMap, bool bSessionOwner)
{
	int ServerPort = 0;
	if (!JsonMap->TryGetNumberField(TEXT("serverPort"), ServerPort)) return 0;
	if (ServerPort <= 0) return ServerPort;
	if (!bSessionOwner) return ServerPort;

	int PortFromNetDriver = GetPortFromNetDriver(InstanceName);
	if (PortFromNetDriver == 0 || PortFromNetDriver == ServerPort) return ServerPort;

	UE_LOG_ONLINE(Error, TEXT("Port advertised [%d] does not match net driver port [%d], ignoring backend, but matchmaking will be broken."), ServerPort, PortFromNetDriver);
	return PortFromNetDriver;
}

FString SerializeRegisterPlayers(FJsonSerializableArray& PublicPlayers, FJsonSerializableArray& PrivatePlayers)
{
	FString Result;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
	FOnlineJsonSerializerWriter Serializer(Writer);

	Serializer.StartObject();
	Serializer.SerializeArray(TEXT("publicPlayers"), PublicPlayers);
	Serializer.SerializeArray(TEXT("privatePlayers"), PrivatePlayers);
	Serializer.EndObject();
	
	Writer->Close();

	return Result;
}

FString SerializeUnregisterPlayers(FJsonSerializableArray& PlayersToUnregister)
{
	FString Result;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Result);
	FOnlineJsonSerializerWriter Serializer(Writer);

	Serializer.SerializeArray(PlayersToUnregister);

	Writer->Close();
	
	return Result;
}

void WriteNamedSession(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FNamedOnlineSession* Session)
{
	if (!Session)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to write null session!"));
		return;
	}

	JsonWriter->WriteObjectStart();

	WriteSession(InstanceName, JsonWriter, Session);

	JsonWriter->WriteArrayStart(TEXT("publicPlayers"));
	for (const TSharedRef<const FUniqueNetId>& PlayerId : Session->RegisteredPlayers)
	{
		JsonWriter->WriteValue(PlayerId->ToString());
	}
	JsonWriter->WriteArrayEnd();

	JsonWriter->WriteArrayStart(TEXT("privatePlayers"));
	JsonWriter->WriteArrayEnd();

	JsonWriter->WriteObjectEnd();
}

void WriteSessionSetting(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FName& Key, const FOnlineSessionSetting& Setting)
{
	FString McpKey;
	if (SessionKeyToMcpKey(Key.ToString(), Setting.Data, McpKey))
	{
		switch (Setting.Data.GetType())
		{
		case EOnlineKeyValuePairDataType::Int32:
			{
				int32 Value;
				Setting.Data.GetValue(Value);
				JsonWriter->WriteValue(McpKey, Value);
				break;
			}
		case EOnlineKeyValuePairDataType::String:
			{
				FString Value;
				Setting.Data.GetValue(Value);

				if (!Value.IsEmpty())
				{
					JsonWriter->WriteValue(McpKey, Value);
				}
				else
				{
					UE_LOG_ONLINE(Warning, TEXT("Unable to write session setting %s: %s"), *Key.ToString(), *Setting.Data.ToString());
				}
				break;
			}
		case EOnlineKeyValuePairDataType::Float:
			{
				double Value;
				Setting.Data.GetValue(Value);
				JsonWriter->WriteValue(McpKey, Value);
				break;
			}
		case EOnlineKeyValuePairDataType::Bool:
			{
				bool Value;
				Setting.Data.GetValue(Value);
				JsonWriter->WriteValue(McpKey, Value);
				break;
			}
		default:
			UE_LOG_ONLINE(Warning, TEXT("Unable to write session setting %s: %s"), *Key.ToString(), *Setting.Data.ToString());
			break;
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Unable to write session setting %s: %s"), *Key.ToString(), *Setting.Data.ToString());
	}
}

void WriteSessionSettings(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSessionSettings& SessionSettings)
{
	JsonWriter->WriteValue(TEXT("maxPublicPlayers"), SessionSettings.NumPublicConnections);
	JsonWriter->WriteValue(TEXT("maxPrivatePlayers"), SessionSettings.NumPrivateConnections);
	JsonWriter->WriteValue(TEXT("shouldAdvertise"), SessionSettings.bShouldAdvertise);
	JsonWriter->WriteValue(TEXT("allowJoinInProgress"), SessionSettings.bAllowJoinInProgress);
	JsonWriter->WriteValue(TEXT("isDedicated"), SessionSettings.bIsDedicated);
	JsonWriter->WriteValue(TEXT("usesStats"), SessionSettings.bUsesStats);
	JsonWriter->WriteValue(TEXT("allowInvites"), SessionSettings.bAllowInvites);
	JsonWriter->WriteValue(TEXT("usesPresence"), SessionSettings.bUsesPresence);
	JsonWriter->WriteValue(TEXT("allowJoinViaPresence"), SessionSettings.bAllowJoinViaPresence);
	JsonWriter->WriteValue(TEXT("allowJoinViaPresenceFriendsOnly"), SessionSettings.bAllowJoinViaPresenceFriendsOnly);
	JsonWriter->WriteValue(TEXT("buildUniqueId"), FString::Printf(TEXT("%d"), SessionSettings.BuildUniqueId));
	JsonWriter->WriteObjectStart(TEXT("attributes"));
	for (FSessionSettings::TConstIterator It(SessionSettings.Settings); It; ++It)
	{
		WriteSessionSetting(InstanceName, JsonWriter, It.Key(), It.Value());
	}
	JsonWriter->WriteObjectEnd();
}

void WriteSession(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSession* Session)
{
	const FOnlineSessionMcp* SessionMcp = (const FOnlineSessionMcp*)Session;

	if (!Session)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to write null session!"));
		return;
	}

	JsonWriter->WriteValue(TEXT("ownerId"), Session->OwningUserId->ToString());
	JsonWriter->WriteValue(TEXT("ownerName"), Session->OwningUserName);
	JsonWriter->WriteValue(TEXT("serverName"), Session->OwningUserName);
	
	WriteSessionSettings(InstanceName, JsonWriter, Session->SessionSettings);
	
	if (Session->SessionInfo.IsValid())
	{
		WriteSessionInfo(InstanceName, JsonWriter, (FOnlineSessionInfoMcp*)Session->SessionInfo.Get());
	}
	else
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("UseLocalIPs")))
		{
			if (ISocketSubsystem::Get())
			{
				bool bCanBindAll;
				TSharedPtr<class FInternetAddr> Addr = ISocketSubsystem::Get()->GetLocalHostAddr(*GLog, bCanBindAll);
				if (Addr.IsValid())
				{
					JsonWriter->WriteValue(TEXT("serverAddress"), Addr->ToString(false));
				}
				else
				{
					UE_LOG_ONLINE(Error, TEXT("Failed to retrieve local ip address"));
					JsonWriter->WriteValue(TEXT("serverAddress"), TEXT("0.0.0.0"));
				}
			}
			else
			{
				UE_LOG_ONLINE(Error, TEXT("Failed to find socket subsystem"));
				JsonWriter->WriteValue(TEXT("serverAddress"), TEXT("0.0.0.0"));
			}
		}
		int PortFromNetDriver = GetPortFromNetDriver(InstanceName);

		if (PortFromNetDriver == 0 && SessionMcp)
		{
			PortFromNetDriver = SessionMcp->UrlConfig.DefaultPort;
		}
		JsonWriter->WriteValue(TEXT("serverPort"), PortFromNetDriver);
	}
	JsonWriter->WriteValue(TEXT("openPrivatePlayers"), Session->NumOpenPrivateConnections);
	JsonWriter->WriteValue(TEXT("openPublicPlayers"), Session->NumOpenPublicConnections);
	if (SessionMcp)
	{
		JsonWriter->WriteValue(TEXT("sortWeight"), SessionMcp->GetSortWeight());
	}
}

void WriteSessionInfo(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSessionInfoMcp* SessionInfo)
{
	if (!SessionInfo)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to write null session!"));
		return;
	}

	check(SessionInfo->SessionId.IsValid());
	JsonWriter->WriteValue(TEXT("id"), SessionInfo->SessionId->ToString());

	if (SessionInfo->HostAddr.IsValid())
	{
		uint32 ServerIp;
		SessionInfo->HostAddr->GetIp(ServerIp);
		JsonWriter->WriteValue(TEXT("serverAddress"), FString::Printf(TEXT("%u"), ServerIp));
		JsonWriter->WriteValue(TEXT("serverPort"), SessionInfo->HostAddr->GetPort());
	}
}

void WriteSearchSettings(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSessionSearch& SearchSettings)
{
	JsonWriter->WriteObjectStart();
	FOnlineSearchSettings TempSearchSettings = SearchSettings.QuerySettings;
	bool bDedicatedOnly = false;
	TempSearchSettings.Get(SEARCH_DEDICATED_ONLY, bDedicatedOnly);
	TempSearchSettings.SearchParams.Remove(SEARCH_DEDICATED_ONLY);

	bool bEmptyOnly = false;
	TempSearchSettings.Get(SEARCH_EMPTY_SERVERS_ONLY, bEmptyOnly);
	TempSearchSettings.SearchParams.Remove(SEARCH_EMPTY_SERVERS_ONLY);

	bool bNotEmpty = false;
	TempSearchSettings.Get(SEARCH_NONEMPTY_SERVERS_ONLY, bNotEmpty);
	TempSearchSettings.SearchParams.Remove(SEARCH_NONEMPTY_SERVERS_ONLY);

	int MinSlotsAvailable = 0;
	TempSearchSettings.Get(SEARCH_MINSLOTSAVAILABLE, MinSlotsAvailable);
	TempSearchSettings.SearchParams.Remove(SEARCH_MINSLOTSAVAILABLE);

	FString ExcludedUsersList;
	TempSearchSettings.Get(SEARCH_EXCLUDE_UNIQUEIDS, ExcludedUsersList);
	TempSearchSettings.SearchParams.Remove(SEARCH_EXCLUDE_UNIQUEIDS);

	JsonWriter->WriteArrayStart(TEXT("criteria"));
	for (const auto& It : TempSearchSettings.SearchParams)
	{
		FName Key = It.Key;
		if (Key != SETTING_MAPNAME && Key != SEARCH_SECURE_SERVERS_ONLY && Key != SEARCH_PRESENCE)
		{
			if (It.Value.ComparisonOp >= EOnlineComparisonOp::In)
			{
				WriteSearchParamDelimited(InstanceName, JsonWriter, Key, It.Value);
			}
			else
			{
				WriteSearchParam(InstanceName, JsonWriter, Key, It.Value);
			}
		}
	}
	JsonWriter->WriteArrayEnd();
	if (bDedicatedOnly)
	{
		JsonWriter->WriteValue(TEXT("requireDedicated"), bDedicatedOnly);
	}

	if (bEmptyOnly)
	{
		if (bNotEmpty) UE_LOG_ONLINE(Warning, TEXT("Can't have empty and non-empty search criteria at the same time! Ignoring non-empty."));
		JsonWriter->WriteValue(TEXT("maxCurrentPlayers"), 0);
	}
	else if (bNotEmpty)
	{
		JsonWriter->WriteValue(TEXT("minCurrentPlayers"), 1);
	}

	if (MinSlotsAvailable > 0)
	{
		JsonWriter->WriteValue(TEXT("openPlayersRequired"), MinSlotsAvailable);
	}

	if (!ExcludedUsersList.IsEmpty())
	{
		TArray<FString> ExcludedUsers;
		if (!ExcludedUsersList.ParseIntoArray(ExcludedUsers, TEXT(";"), true))
		{
			UE_LOG_ONLINE(Warning, TEXT("Failed to parse excluded users search criteria %s"), *ExcludedUsersList);
		}
		else
		{
			JsonWriter->WriteArrayStart(TEXT("excludePlayers"));
			for (const FString& ExcludedUser : ExcludedUsers)
			{
				JsonWriter->WriteValue(ExcludedUser);
			}
			JsonWriter->WriteArrayEnd();
		}
	}

	JsonWriter->WriteValue(TEXT("buildUniqueId"), FString::Printf(TEXT("%d"), GetBuildUniqueId()));
	JsonWriter->WriteValue(TEXT("maxResults"), SearchSettings.MaxSearchResults);
	JsonWriter->WriteObjectEnd();
}

void WriteSearchParam(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, FName Key, const FOnlineSessionSearchParam& SearchParam)
{
	FString KeyStr;
	if (!SessionKeyToMcpKey(Key.ToString(), SearchParam.Data, KeyStr))
	{
		FString Identifier = SearchParam.Data.ToString();
		FString Operation = EOnlineComparisonOp::ToString(SearchParam.ComparisonOp);
		UE_LOG_ONLINE(Warning, TEXT("Unable to write search parameter Value=%s : %s"), *Identifier, *Operation);
		return;
	}
	switch (SearchParam.Data.GetType())
	{
	case EOnlineKeyValuePairDataType::Int32:
		{
			int32 Value;
			SearchParam.Data.GetValue(Value);
			JsonWriter->WriteObjectStart();
			JsonWriter->WriteValue(TEXT("type"), ToMcpCompareOp(SearchParam.ComparisonOp));
			JsonWriter->WriteValue(TEXT("key"), KeyStr);
			JsonWriter->WriteValue(TEXT("value"), Value);
			JsonWriter->WriteObjectEnd();
			break;
		}
	case EOnlineKeyValuePairDataType::String:
		{
			FString Value;
			SearchParam.Data.GetValue(Value);
			JsonWriter->WriteObjectStart();
			JsonWriter->WriteValue(TEXT("type"), ToMcpCompareOp(SearchParam.ComparisonOp));
			JsonWriter->WriteValue(TEXT("key"), KeyStr);
			JsonWriter->WriteValue(TEXT("value"), Value);
			JsonWriter->WriteObjectEnd();
			break;
		}
	case EOnlineKeyValuePairDataType::Float:
		{
			float Value;
			SearchParam.Data.GetValue(Value);
			JsonWriter->WriteObjectStart();
			JsonWriter->WriteValue(TEXT("type"), ToMcpCompareOp(SearchParam.ComparisonOp));
			JsonWriter->WriteValue(TEXT("key"), KeyStr);
			JsonWriter->WriteValue(TEXT("value"), Value);
			JsonWriter->WriteObjectEnd();
			break;
		}
	case EOnlineKeyValuePairDataType::Bool:
		{
			bool Value;
			SearchParam.Data.GetValue(Value);
			JsonWriter->WriteObjectStart();
			JsonWriter->WriteValue(TEXT("type"), ToMcpCompareOp(SearchParam.ComparisonOp));
			JsonWriter->WriteValue(TEXT("key"), KeyStr);
			JsonWriter->WriteValue(TEXT("value"), Value);
			JsonWriter->WriteObjectEnd();
			break;
		}
	default:
		UE_LOG_ONLINE(Warning, TEXT("Unable to write search parameter %s"), *SearchParam.ToString());
	}
}

void WriteSearchParamDelimited(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, FName Key, const FOnlineSessionSearchParam& SearchParam)
{
	FString KeyStr;
	if (!SessionKeyToMcpKey(Key.ToString(), SearchParam.Data, KeyStr))
	{
		FString Identifier = SearchParam.Data.ToString();
		FString Operation = EOnlineComparisonOp::ToString(SearchParam.ComparisonOp);
		UE_LOG_ONLINE(Warning, TEXT("Unable to write tokenized search parameter Value=%s : %s"), *Identifier, *Operation);
		return;
	}

	if (SearchParam.Data.GetType() == EOnlineKeyValuePairDataType::String)
	{
		TArray<FString> Values;
		FString Value;
		SearchParam.Data.GetValue(Value);
		if (!Value.IsEmpty())
		{
			if (Value.ParseIntoArray(Values, TEXT(";"), true) > 0)
			{
				JsonWriter->WriteObjectStart();
				JsonWriter->WriteValue(TEXT("type"), ToMcpCompareOp(SearchParam.ComparisonOp));
				JsonWriter->WriteValue(TEXT("key"), KeyStr);
				JsonWriter->WriteArrayStart(TEXT("values"));
				for (const FString& SingleValue : Values)
				{
					JsonWriter->WriteValue(SingleValue);
				}
				JsonWriter->WriteArrayEnd();
				JsonWriter->WriteObjectEnd();
			}
			else
			{
				UE_LOG_ONLINE(Warning, TEXT("No tokenized search elements in parameter %s"), *SearchParam.ToString());
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("Unable to write tokenized search parameter %s"), *SearchParam.ToString());
		}
	}
	else
	{
		FString Identifier = SearchParam.Data.ToString();
		FString Operation = EOnlineComparisonOp::ToString(SearchParam.ComparisonOp);
		UE_LOG_ONLINE(Warning, TEXT("Unable to write tokenized search parameter Value=%s : %s"), *Identifier, *Operation);
	}
}

void ReadSessionForConnectionCounts(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FNamedOnlineSession* Session, bool bOwnsSession)
{
	FNamedOnlineSessionMcp* SessionMcp = static_cast<FNamedOnlineSessionMcp*>(Session);
	if (!SessionMcp)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to read null session for update!"));
		return;
	}

	Session->NumOpenPrivateConnections = JsonObject->GetNumberField("openPrivatePlayers");
	Session->NumOpenPublicConnections = JsonObject->GetNumberField("openPublicPlayers");
	GetAndCompareServerPort(InstanceName, JsonObject, bOwnsSession);
	TArray<TSharedPtr<FJsonValue>> AllPublicPlayers = JsonObject->GetArrayField("publicPlayers");
	TArray<TSharedPtr<FJsonValue>> AllPrivatePlayers = JsonObject->GetArrayField("privatePlayers");

	TArray<FString> BackendPlayerList;
	for (const TSharedPtr<FJsonValue>& PlayerValue : AllPublicPlayers)
	{
		BackendPlayerList.Add(PlayerValue->AsString());
	}

	for (const TSharedPtr<FJsonValue>& PlayerValue : AllPrivatePlayers)
	{
		BackendPlayerList.Add(PlayerValue->AsString());
	}
	int NumMatches = 0;

	for (const FString& BackendPlayerId : BackendPlayerList)
	{
		for (const TSharedRef<const FUniqueNetId>& LocalPlayerId : Session->RegisteredPlayers)
		{
			if (LocalPlayerId->ToString() == BackendPlayerId)
			{
				++NumMatches;
				break;
			}
		}
	}

	const int NumBackendPlayers = AllPublicPlayers.Num() + AllPrivatePlayers.Num();
	const int NumLocalPlayers = Session->RegisteredPlayers.Num();
	const int NumPendingAdds = SessionMcp->NumPendingAddRegistrants;
	const int NumPendingRemoves = SessionMcp->NumPendingRemoveRegistrants;
	const int NumPublicConnections = SessionMcp->SessionSettings.NumPublicConnections;
	const int NumPrivateConnections = SessionMcp->SessionSettings.NumPrivateConnections;
	const int NumOpenPublicConnections = SessionMcp->NumOpenPublicConnections;
	const int NumOpenPrivateConnections = SessionMcp->NumOpenPrivateConnections;

	bool bMismatch = false;

	if (NumMatches != NumLocalPlayers - NumPendingAdds)
	{
		UE_LOG_ONLINE(Warning, TEXT("Local registration view mismatch"));
		bMismatch = true;
	}
	if (NumMatches != NumBackendPlayers - NumPendingRemoves)
	{
		UE_LOG_ONLINE(Warning, TEXT("Remote registration view mismatch"));
		bMismatch = true;
	}

	const int NumLocalSlots = NumLocalPlayers + NumPendingRemoves - NumPendingAdds;
	const int NumPublicRemoteSlots = NumPublicConnections - NumOpenPublicConnections;
	const int NumPrivateRemoteSlots = NumPrivateConnections - NumOpenPrivateConnections;

	if (NumPublicRemoteSlots + NumPrivateRemoteSlots != NumLocalSlots)
	{
		UE_LOG_ONLINE(Warning, TEXT("Open slots count mismatch"));
		bMismatch = true;
	}

	if (bMismatch)
	{
		UE_LOG_ONLINE(Warning,
		              TEXT("Session: %s, mismatch in player registration\n")
		              TEXT("maxpub: %d maxpriv: %d\n")
		              TEXT("openpub: %d openpriv: %d\n")
		              TEXT("backend: %d local: %d nummatches: %d\n")
		              TEXT("pendingadds: %d pendingremoves: %d"),
		              *SessionMcp->SessionName.ToString(),
		              NumPublicConnections, NumPrivateConnections,
		              NumOpenPublicConnections, NumOpenPrivateConnections,
		              NumBackendPlayers, NumLocalPlayers, NumMatches,
		              NumPendingAdds, NumPendingRemoves
		);
	}
}

void ReadSessionInfo(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSessionInfoMcp* SessionInfo, bool bSessionOwner)
{
	if (!SessionInfo)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to read null session info!"));
		return;
	}

	FString SessionIdStr;
	if (JsonObject->TryGetStringField(TEXT("id"), SessionIdStr))
	{
		SessionInfo->SessionId = MakeShared<FUniqueNetIdString>(SessionIdStr);
	}

	JsonObject->TryGetStringField(TEXT("lastUpdated"), SessionInfo->LastUpdated);

	if (SessionInfo->HostAddr.IsValid())
	{
		FString HostAddrStr;
		if (JsonObject->TryGetStringField(TEXT("serverAddress"), HostAddrStr))
		{
			if (HostAddrStr == TEXT("0:0:0:0:0:0:0:1"))
			{
				HostAddrStr = TEXT("127.0.0.1");
			}

			bool bIsValid;
			SessionInfo->HostAddr->SetIp(*HostAddrStr, bIsValid);
			if (!bIsValid)
			{
				uint32 HostIp = FCString::Atoi(*HostAddrStr);
				if (HostIp > 0)
				{
					SessionInfo->HostAddr->SetIp(HostIp);
				}
				else
				{
					UE_LOG_ONLINE(Error, TEXT("Failed to parse ip address %s"), *HostAddrStr);
				}
			}
		}

		int32 ServerPort = GetAndCompareServerPort(InstanceName, JsonObject, bSessionOwner);
		if (ServerPort > 0)
		{
			SessionInfo->HostAddr->SetPort(ServerPort);
		}
	}
}

void ReadSession(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSession* Session, bool bSessionOwner)
{
	if (!Session)
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to read null session!"));
		return;
	}

	FString OwningUserIdStr = JsonObject->GetStringField("ownerId");
	IOnlineIdentityPtr IdentityInt = IOnlineSubsystem::Get(MCP_SUBSYSTEM)->GetIdentityInterface();
	if (IdentityInt.IsValid())
	{
		Session->OwningUserId = IdentityInt->CreateUniquePlayerId(OwningUserIdStr);
	}

	Session->OwningUserName = JsonObject->GetStringField("ownerName");
	Session->OwningUserName = JsonObject->GetStringField("serverName");

	ReadSessionSettings(InstanceName, JsonObject, &Session->SessionSettings);
	if (Session->SessionInfo.IsValid())
	{
		ReadSessionInfo(InstanceName, JsonObject, static_cast<FOnlineSessionInfoMcp*>(Session->SessionInfo.Get()), bSessionOwner);
	}
	Session->NumOpenPrivateConnections = JsonObject->GetIntegerField("openPrivatePlayers");
	Session->NumOpenPublicConnections = JsonObject->GetIntegerField("openPublicPlayers");
}

void ReadNamedSession(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FNamedOnlineSession* Session)
{
	if (Session)
	{
		ReadSession(InstanceName, JsonObject, Session, true);
	}
	else
	{
		UE_LOG_ONLINE(Error, TEXT("Unable to read null named session!"));
	}
}
