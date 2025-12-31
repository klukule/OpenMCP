#pragma  once
#include "OnlineJsonSerializer.h"
#include "OnlineSubsystemTypes.h"

void ReadNamedSession(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FNamedOnlineSession* Session);
void ReadSession(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSession* Session, bool bSessionOwner);
void ReadSessionInfo(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSessionInfoMcp* SessionInfo, bool bSessionOwner);
void ReadSessionSettings(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FOnlineSessionSettings* SessionSettings);
bool ReadSessionSetting(FName InstanceName, const FString& McpKey, const TSharedPtr<FJsonObject>& JsonMap, FOnlineSessionSettings* SessionSettings);
void ReadSessionForConnectionCounts(FName InstanceName, const TSharedRef<FJsonObject>& JsonObject, FNamedOnlineSession* Session, bool bOwnsSession);

int32 GetAndCompareServerPort(FName InstanceName, const TSharedPtr<FJsonObject>& JsonMap, bool bSessionOwner);
FString SerializeRegisterPlayers(FJsonSerializableArray& PublicPlayers, FJsonSerializableArray& PrivatePlayers);
FString SerializeUnregisterPlayers(FJsonSerializableArray& PlayersToUnregister);

void WriteNamedSession(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FNamedOnlineSession* Session);
void WriteSession(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSession* Session);
void WriteSessionInfo(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSessionInfoMcp* SessionInfo);
void WriteSearchSettings(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, const FOnlineSessionSearch& SearchSettings);
void WriteSearchParam(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, FName Key, const FOnlineSessionSearchParam& SearchParam);
void WriteSearchParamDelimited(FName InstanceName, const TSharedRef<TJsonWriter<>>& JsonWriter, FName Key, const FOnlineSessionSearchParam& SearchParam);
