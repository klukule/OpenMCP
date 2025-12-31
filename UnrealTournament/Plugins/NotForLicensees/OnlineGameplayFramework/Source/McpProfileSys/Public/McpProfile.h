// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "OnlineSubsystemTypes.h"
#include "McpProfileGroup.h"
#include "JsonObjectWrapper.h"
#include "McpProfile.generated.h"

class FUniqueNetId;
class FMcpItem;
class FJsonObject;
class FJsonValue;
struct FMcpQueryResult;
struct FMcpProfileChangeRequest;

DECLARE_MULTICAST_DELEGATE_OneParam(FMcpHandleStatsChange, int64);

DECLARE_MULTICAST_DELEGATE_TwoParams(FMcpHandleInventoryChange, const TSet<FString>&, int64);

UCLASS(config=Engine)
class MCPPROFILESYS_API UMcpProfile : public UObject
{
	GENERATED_UCLASS_BODY()
public:
	FORCEINLINE FOnlineSubsystemMcp* GetOnlineSubMcp() const { return OnlineSubMcp; }

	FORCEINLINE UMcpProfileGroup& GetProfileGroup() const
	{
		check(ProfileGroup);
		return *ProfileGroup;
	}

	FORCEINLINE const FString& GetProfileId() const { return ProfileId; }
	FORCEINLINE int64 GetProfileRevision() const { return ProfileRevision; }
	FORCEINLINE bool HasValidProfileData() const { return ProfileRevision >= 0; }
	FORCEINLINE bool IsLockOperationPending() const { return bProfileLockOperationPending; }
	FORCEINLINE bool IsProfileWriteLockHeld() const { return bProfileWriteLocked; }
	FORCEINLINE FDateTime GetWriteLockExpireTime() const { return ProfileWriteLockExpireTime; }

	void LockProfileForWrite(const FMcpQueryComplete& Callback);
	void UnlockProfileForWrite(const FMcpQueryComplete& Callback);
	void EmergencyUnlockProfile();

	void ForceQueryProfile(const FMcpQueryComplete& Callback);
	void ForceQueryProfile(FBaseUrlContext& Context);
	FORCEINLINE bool IsProfileQueryInProgress() const { return FullProfileQueryQueued > 0; }

	void CheatResetProfile(bool bAllProfiles = true);

	FORCEINLINE FMcpHandleStatsChange& OnStatsUpdated() { return StatsUpdatedDelegate; }
	FORCEINLINE FMcpHandleStatsChange& OnStatChanged(const FString& StatName) { return StatsChangedMap.FindOrAdd(StatName); }

	FORCEINLINE FMcpHandleInventoryChange& OnInventoryUpdated() { return ItemsUpdatedDelegate; }

	FORCEINLINE FMcpHandleNotification& OnHandleNotification() { return HandleNotificationDelegate; }

	FString ToDebugString() const;

	TSharedPtr<const FJsonValue> GetStat(const FString& StatName) const
	{
		const TSharedPtr<FJsonValue>* StatValue = Stats.Find(StatName);
		return StatValue ? *StatValue : TSharedPtr<FJsonValue>();
	}

	bool GetBoolStat(const FString& StatName, bool& ValueOut) const;

	bool GetIntStat(const FString& StatName, int32& ValueOut) const;

	bool GetStringStat(const FString& StatName, FString& ValueOut) const;

	bool GetDateTimeStat(const FString& StatName, FDateTime& ValueOut) const;

	TSharedPtr<const FMcpItem> GetItem(const FString& InstanceId) const;

	const TSet<FString>* GetItemsByType(const FString& ItemTypeOrTemplateId) const;

	void GetItemsByType(const FString& ItemTypeOrTemplateId, TArray<TSharedPtr<const FMcpItem>>& OutItems) const;

	TSharedPtr<const FMcpItem> FindItemByTemplate(const FString& TemplateId) const;

	void FindItemsByTemplate(const FString& TemplateId, TArray<TSharedPtr<const FMcpItem>>& OutItems) const;

	int32 GetMtxBalance() const;

	int32 GetItemCount(const FString& TemplateId) const;

	static const FString MTX_TEMPLATE_IDS[8];

public:
	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

private:

	UFUNCTION(ServiceRequest(MCP))
	void DeleteProfile(UPARAM(NotReplicated) FClientUrlContext& Context);

	UFUNCTION(ServiceRequest(MCP))
	void DeleteAllProfiles(UPARAM(NotReplicated) FClientUrlContext& Context);

	UFUNCTION(ServiceRequest(MCP))
	void QueryProfile(UPARAM(NotReplicated) FBaseUrlContext& Context);

	UFUNCTION(ServiceRequest(MCP))
	void LockProfileForWrite(const FString& Code, int32 Timeout, UPARAM(NotReplicated) FDedicatedServerUrlContext& Context);

	UFUNCTION(ServiceRequest(MCP))
	void UnlockProfileForWrite(const FString& Code, UPARAM(NotReplicated) FDedicatedServerUrlContext& Context);

public:
	virtual bool IsItemOwned(const FString& TemplateId) const { return FindItemByTemplate(TemplateId).IsValid(); }

protected:
	friend class FMcpItem;
	friend class UMcpProfileGroup;

	virtual void Initialize(UMcpProfileGroup* ProfileGroup, const FString& ProfileId);

	virtual void Reset() { ResetInternal(); }

	FORCEINLINE const TMap<FString, TSharedPtr<FJsonValue>>& GetAllStats() const { return Stats; }

	const TMap<FString, TSharedRef<FMcpItem>>& GetAllItems() const;

	TMap<FString, TSharedPtr<FJsonValue>> Stats;

	void AddItem(const TSharedRef<FMcpItem>& ItemToAdd);

	bool RemoveItem(FString ItemId);

	virtual void SetShouldCreateInstances(bool bShouldCreateInstances);

	virtual UObject* CreateItemInstance(UClass* InstanceClass, FString InstanceId);

	virtual void ItemPostLoad(FMcpItem* Item);

	virtual bool PrepareRpcCommand(const FString& CommandName, const TSharedRef<IHttpRequest>& HttpRequest, const TSharedRef<FJsonObject>& JsonObject);

	virtual void PrepareHttpRequest(const TSharedRef<IHttpRequest>& HttpRequest);

	bool GenerateProfileDeltaCommand(FMcpProfileChangeRequest& Changes, TSharedPtr<const FMcpItem> OldItem, TSharedPtr<const FMcpItem> NewItem);

	bool BuildProfileChanges(FMcpProfileChangeRequest& Changes, TSet<class IMcpItemAware*>& ItemInstances, TMap<FString, TSharedPtr<FJsonValue>>& ChangedStats);

	bool HandleFullProfileUpdate(const TSharedPtr<FJsonObject>& ProfileObj, TSet<FString>* OutStatsUpdated, TSet<FString>* OutItemTypesUpdated, int64 NewProfileRevision, int64 OldProfileRevision);

	bool HandleProfileDeltaCommand(const TSharedPtr<FJsonObject>& Change, TSet<FString>* OutStatsUpdated, TSet<FString>* OutItemTypesUpdated, int64 NewProfileRevision, int64 OldProfileRevision);

	void SetProfileRevision(int64 NewRevision);

private:
	void ResetInternal();

	void OnQueryProfileComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback);

	void OnLockProfileForWriteComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback);

	void OnUnlockProfileForWriteComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback);
	void OnEmergencyUnlockProfileComplete(const FMcpQueryResult& Response);

	virtual bool CallRemoteFunction(UFunction* Function, void* Parameters, struct FOutParmRec* OutParms, FFrame* Stack) override;

	virtual int32 GetFunctionCallspace(UFunction* Function, void* Parameters, FFrame* Stack) override;

	void HandleMcpResponse(const TSharedPtr<FJsonObject>& JsonPayload, FMcpQueryResult& QueryResult);

protected:
	TMap<FString, UClass*> ClassMap;

	UPROPERTY()
	FString DebugName;

private:
	FOnlineSubsystemMcp* OnlineSubMcp;

	UPROPERTY()
	UMcpProfileGroup* ProfileGroup;

	UPROPERTY()
	FString ProfileId;

	UPROPERTY()
	int64 ProfileRevision;

	UPROPERTY()
	int32 FullProfileQueryQueued;

	UPROPERTY()
	bool bShouldCreateInstances;

	UPROPERTY()
	bool bProfileLockOperationPending;

	UPROPERTY()
	bool bProfileWriteLocked;

	UPROPERTY()
	FDateTime ProfileWriteLockExpireTime;

	UPROPERTY()
	bool bProfileUnlockOperationPending;

	TArray<FMcpQueryComplete> PendingForceQueryDelegates;
	FMcpHandleStatsChange StatsUpdatedDelegate;
	FMcpHandleInventoryChange ItemsUpdatedDelegate;
	TMap<FString, FMcpHandleStatsChange> StatsChangedMap;
	FMcpHandleNotification HandleNotificationDelegate;
	TSharedPtr<struct FMcpItemsContainer> ItemsContainer;

	mutable int64 MtxBalanceCacheVersion;
	mutable int32 MtxBalanceCache;
};

class MCPPROFILESYS_API FMcpItem : public TSharedFromThis<FMcpItem>
{
public:
	FString ItemType;
	FString InstanceId;
	FString TemplateId;
	int32 Quantity;
	TMap<FString, TSharedPtr<FJsonValue>> Attributes;
	UObject* Instance;
	int64 LastUpdate;
	TWeakObjectPtr<class UMcpProfile> OwningProfile;

	FMcpItem(const FString& ItemId) :
		InstanceId(ItemId),
		Quantity(1),
		Instance(NULL),
		LastUpdate(-1) {}

	TSharedPtr<FJsonValue> GetAttribute(const FString& Key) const;
	double GetAttributeAsNumber(const FString& Key, double Default = 0.0) const;
	int32 GetAttributeAsInteger(const FString& Key, int32 Default = 0) const;
	FString GetAttributeAsString(const FString& Key, const FString& Default = FString()) const;
	bool GetAttributeAsBool(const FString& Key, bool Default = false) const;

	bool Initialize(const TSharedRef<FJsonObject>& JsonObject, int64 ProfileRevision, class UMcpProfile* InOwningProfile);
	bool InitializeInstance(class UMcpProfile* InOwningProfile, bool bCreateInstance, bool bForceReinitialize);

	void PostAdd();

	bool ConvertToJson(TSharedRef<FJsonObject>& JsonObject) const;
};

template <typename ReturnType>
class FMcpCacher
{
public:
	FMcpCacher(const ReturnType& InitialValue)
		: CacheVersion(-1)
		, CacheValue(InitialValue) {}

	FMcpCacher()
		: CacheVersion(-1)
		, CacheValue() {}

	FORCEINLINE void Invalidate() const { CacheVersion = -1; }

	template <typename MCP_PROFILE_T, class LambdaType>
	inline const ReturnType& GetCached(MCP_PROFILE_T* McpProfile, LambdaType Lambda) const
	{
		if (McpProfile)
		{
			int64 CurrentRev = McpProfile->GetProfileRevision();
			if (CurrentRev != CacheVersion)
			{
				CacheValue = Lambda(McpProfile);
				CacheVersion = CurrentRev;
			}
		}
		return CacheValue;
	}

private:
	mutable int64 CacheVersion;
	mutable ReturnType CacheValue;
};


USTRUCT()
struct MCPPROFILESYS_API FMcpAddItemRequest
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemId;

	UPROPERTY()
	FString TemplateId;

	UPROPERTY()
	int32 Quantity;

	UPROPERTY()
	FJsonObjectWrapper Attributes;
};

USTRUCT()
struct MCPPROFILESYS_API FMcpRemoveItemRequest
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemId;
};

USTRUCT()
struct MCPPROFILESYS_API FMcpChangeQuantityRequest
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemId;

	UPROPERTY()
	int32 DeltaQuantity;
};

USTRUCT()
struct MCPPROFILESYS_API FMcpChangeAttributesRequest
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	FString ItemId;

	UPROPERTY()
	FJsonObjectWrapper Attributes;
};

USTRUCT()
struct MCPPROFILESYS_API FMcpProfileChangeRequest
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY()
	int32 BaseProfileRevision;

	UPROPERTY()
	TArray<FMcpAddItemRequest> AddRequests;

	UPROPERTY()
	TArray<FMcpRemoveItemRequest> RemoveRequests;

	UPROPERTY()
	TArray<FMcpChangeQuantityRequest> ChangeQuantityRequests;

	UPROPERTY()
	TArray<FMcpChangeAttributesRequest> ChangeAttributesRequests;

	UPROPERTY()
	TArray<FJsonObjectWrapper> ChangeStatRequests;

	FMcpProfileChangeRequest()
		: BaseProfileRevision(INDEX_NONE) {}
};
