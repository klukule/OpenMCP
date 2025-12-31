// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "McpProfileSysPCH.h"
#include "OnlineIdentityMcp.h"
#include "McpProfile.h"
#include "McpProfileGroup.h"
#include "McpItemAware.h"
#include "GameServiceMcp.h"
#include "McpQueryResult.h"
#include "JsonUtilities.h"
#include "OnlineHttpRequest.h"
#include "OnlineNotification.h"

#define LOCTEXT_NAMESPACE "UMcpProfile"

///////////////////////////////////////////////////////////////////////////////////////////
// FMcpItemsContainer

struct FMcpItemsContainer
{
	friend class UMcpProfile;

public:
	FMcpItemsContainer() {}

	TSharedPtr<const FMcpItem> GetItem(const FString& InstanceId) const
	{
		const TSharedRef<FMcpItem>* ItemValue = Items.Find(InstanceId);
		return ItemValue ? *ItemValue : TSharedPtr<const FMcpItem>();
	}

	void GetItemsByType(const FString& ItemTypeOrTemplateId, TArray<TSharedPtr<const FMcpItem>>& OutItems) const
	{
		const TSet<FString>* WantedItems = GetItemsByType(ItemTypeOrTemplateId);
		if (WantedItems)
		{
			OutItems.Empty();

			for (const auto& It : *WantedItems)
			{
				const TSharedPtr<const FMcpItem>& Item = GetItem(It);
				OutItems.Add(Item);
			}
		}
	}

	const TSet<FString>* GetItemsByType(const FString& ItemTypeOrTemplateId) const
	{
		return ItemsByType.Find(ItemTypeOrTemplateId);
	}

	void AddItem(const TSharedRef<FMcpItem>& ItemToAdd)
	{
		Items.Add(ItemToAdd->InstanceId, ItemToAdd);
		ItemsByType.FindOrAdd(ItemToAdd->ItemType).Add(ItemToAdd->InstanceId);
		ItemsByType.FindOrAdd(ItemToAdd->TemplateId).Add(ItemToAdd->InstanceId);
	}

	bool RemoveItem(FString ItemId)
	{
		TSharedPtr<const FMcpItem> Item = GetItem(ItemId);
		if (Item.IsValid())
		{
			ItemsByType.FindOrAdd(Item->ItemType).Remove(Item->InstanceId);
			ItemsByType.FindOrAdd(Item->TemplateId).Remove(Item->InstanceId);
			Items.Remove(Item->InstanceId);
			return true;
		}
		return false;
	}

	void EmptyItems()
	{
		Items.Empty();
		ItemsByType.Empty();
	}

protected:
	TSharedPtr<FMcpItem> GetEditableItem(const FString& InstanceId) const
	{
		const TSharedRef<FMcpItem>* ItemValue = Items.Find(InstanceId);
		return ItemValue ? *ItemValue : TSharedPtr<FMcpItem>();
	}

	const TMap<FString, TSharedRef<FMcpItem>>& GetAllItems() const
	{
		return Items;
	}

private:
	TMap<FString, TSharedRef<FMcpItem>> Items;
	TMap<FString, TSet<FString>> ItemsByType;
};

///////////////////////////////////////////////////////////////////////////

const FString UMcpProfile::MTX_TEMPLATE_IDS[] = {
	FString(TEXT("Currency:MtxPurchased")),
	FString(TEXT("Currency:MtxPurchaseBonus")),
	FString(TEXT("Currency:MtxGiveaway")),
	FString(TEXT("Currency:MtxComplimentary")),
	FString(TEXT("Currency.MtxPurchased")),
	FString(TEXT("Currency.MtxPurchaseBonus")),
	FString(TEXT("Currency.MtxGiveaway")),
	FString(TEXT("Currency.MtxComplimentary"))
};

UMcpProfile::UMcpProfile(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	OnlineSubMcp = nullptr;
	ProfileGroup = nullptr;
	bShouldCreateInstances = true;
	bProfileLockOperationPending = false;
	bProfileUnlockOperationPending = false;
	bProfileWriteLocked = false;
	ProfileWriteLockExpireTime = FDateTime::MinValue();
	ResetInternal();
}

void UMcpProfile::ResetInternal()
{
	ProfileRevision = -1;
	FullProfileQueryQueued = 0;
	MtxBalanceCacheVersion = -1;
	MtxBalanceCache = 0;
	ItemsContainer = MakeShareable(new FMcpItemsContainer());
	bShouldCreateInstances = true;
	Stats.Empty();
}

void UMcpProfile::Initialize(UMcpProfileGroup* ProfileGroupIn, const FString& ProfileIdIn)
{
	check(ProfileGroupIn);
	ProfileGroup = ProfileGroupIn;

	check(!ProfileIdIn.IsEmpty());
	ProfileId = ProfileIdIn;

	OnlineSubMcp = ProfileGroup->GetOnlineSubMcp();

	DebugName = FString::Printf(TEXT("%s accountId=%s profileId=%s"), *GetProfileGroup().GetPlayerName(), *GetProfileGroup().GetGameAccountId().ToString(), *GetProfileId());
}

bool UMcpProfile::GetBoolStat(const FString& StatName, bool& ValueOut) const
{
	TSharedPtr<const FJsonValue> StatPtr = GetStat(StatName);
	if (!StatPtr.IsValid() || StatPtr->Type != EJson::Boolean)
	{
		return false;
	}

	ValueOut = StatPtr->AsBool();
	return true;
}

bool UMcpProfile::GetIntStat(const FString& StatName, int32& ValueOut) const
{
	TSharedPtr<const FJsonValue> StatPtr = GetStat(StatName);
	if (!StatPtr.IsValid() || StatPtr->Type != EJson::Number)
	{
		return false;
	}

	ValueOut = FMath::FloorToInt(StatPtr->AsNumber());
	return true;
}

bool UMcpProfile::GetStringStat(const FString& StatName, FString& ValueOut) const
{
	TSharedPtr<const FJsonValue> StatPtr = GetStat(StatName);
	if (!StatPtr.IsValid() || StatPtr->Type != EJson::String)
	{
		return false;
	}

	ValueOut = StatPtr->AsString();
	return true;
}

bool UMcpProfile::GetDateTimeStat(const FString& StatName, FDateTime& ValueOut) const
{
	TSharedPtr<const FJsonValue> StatPtr = GetStat(StatName);
	if (!StatPtr.IsValid() || StatPtr->Type != EJson::String)
	{
		return false;
	}

	FString StringVal = StatPtr->AsString();
	if (StringVal == TEXT("now"))
	{
		ValueOut = GetProfileGroup().GetServerDateTime();
		return true;
	}
	else if (StringVal == TEXT("min"))
	{
		ValueOut = FDateTime::MinValue();
		return true;
	}
	else if (StringVal == TEXT("max"))
	{
		ValueOut = FDateTime::MaxValue();
		return true;
	}

	return FDateTime::ParseIso8601(*StringVal, ValueOut);
}

int32 UMcpProfile::GetItemCount(const FString& TemplateId) const
{
	int32 Quantity = 0;
	const TSet<FString>* WantedItems = GetItemsByType(TemplateId);
	if (WantedItems)
	{
		for (const auto& It : *WantedItems)
		{
			const TSharedPtr<const FMcpItem>& Item = GetItem(It);
			Quantity += Item->Quantity;
		}
	}
	return Quantity;
}

int32 UMcpProfile::GetMtxBalance() const
{
	if (MtxBalanceCacheVersion != ProfileRevision)
	{
		MtxBalanceCacheVersion = ProfileRevision;
		MtxBalanceCache = 0;
		for (const auto& TemplateId : MTX_TEMPLATE_IDS)
		{
			MtxBalanceCache += GetItemCount(TemplateId);
		}
	}
	return MtxBalanceCache;
}

const TMap<FString, TSharedRef<FMcpItem>>& UMcpProfile::GetAllItems() const
{
	return ItemsContainer->GetAllItems();
}

TSharedPtr<const FMcpItem> UMcpProfile::GetItem(const FString& InstanceId) const
{
	return ItemsContainer->GetItem(InstanceId);
}

FString UMcpProfile::ToDebugString() const
{
	FString Output;
	Output += FString::Printf(TEXT("%s's Stats:\n"), *GetProfileGroup().GetPlayerName());
	for (const auto& It : Stats)
	{
		Output += FString::Printf(TEXT("  %s = %s\n"), *It.Key, *It.Value->AsString());
	}
	Output += FString::Printf(TEXT("%s's Inventory:\n"), *GetProfileGroup().GetPlayerName());
	for (const auto& It : ItemsContainer->GetAllItems())
	{
		Output += FString::Printf(TEXT("  %d x %s [%s]\n"), It.Value->Quantity, *It.Value->TemplateId, *It.Value->InstanceId);
	}
	return Output;
}

void UMcpProfile::LockProfileForWrite(const FMcpQueryComplete& Callback)
{
	check(!IsProfileWriteLockHeld());
	check(GetProfileGroup().IsActingAsServer());

	check(!bProfileLockOperationPending);
	bProfileLockOperationPending = true;

	UMcpProfileGroup& MyProfileGroup = GetProfileGroup();

	FDedicatedServerUrlContext Context(FMcpQueryComplete::CreateUObject(this, &ThisClass::OnLockProfileForWriteComplete, Callback));

	LockProfileForWrite(MyProfileGroup.GetLockCode(), MyProfileGroup.GetProfileLockTimeout(), Context);
}

void UMcpProfile::OnLockProfileForWriteComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback)
{
	bProfileLockOperationPending = false;

	if (Response.bSucceeded)
	{
		UE_LOG(LogProfileSys, Log, TEXT("Write Lock acquired for *%s"), *DebugName);
		bProfileWriteLocked = true;

		UMcpProfileGroup& MyProfileGroup = GetProfileGroup();
		MyProfileGroup.AddLockedProfile(this);
	}
	else
	{
		UE_LOG(LogProfileSys, Warning, TEXT("Profile Write Lock failed *%s, error message: %s"), *DebugName, *Response.ErrorMessage.ToString());
	}

	OuterCallback.ExecuteIfBound(Response);
}

void UMcpProfile::UnlockProfileForWrite(const FMcpQueryComplete& Callback)
{
	check(IsProfileWriteLockHeld());
	check(GetProfileGroup().IsActingAsServer());
	check(!bProfileLockOperationPending);
	bProfileLockOperationPending = true;
	bProfileUnlockOperationPending = true;

	FDedicatedServerUrlContext Context(FMcpQueryComplete::CreateUObject(this, &ThisClass::OnUnlockProfileForWriteComplete, Callback));

	UnlockProfileForWrite(GetProfileGroup().GetLockCode(), Context);
}

void UMcpProfile::OnUnlockProfileForWriteComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback)
{
	check(bProfileLockOperationPending);
	bProfileLockOperationPending = false;
	bProfileUnlockOperationPending = false;

	if (Response.bSucceeded)
	{
		UE_LOG(LogProfileSys, Log, TEXT("Write Lock released for *%s"), *DebugName);
	}
	else
	{
		UE_LOG(LogProfileSys, Warning, TEXT("Profile Write Unlock failed for *%s, error message: %s"), *DebugName, *Response.ErrorMessage.ToString());
	}

	OuterCallback.ExecuteIfBound(Response);
}

void UMcpProfile::EmergencyUnlockProfile()
{
	if (!bProfileLockOperationPending && !bProfileUnlockOperationPending && !IsProfileWriteLockHeld())
	{
		return;
	}

	bProfileLockOperationPending = true;
	bProfileUnlockOperationPending = true;

	FDedicatedServerUrlContext Context(FMcpQueryComplete::CreateUObject(this, &ThisClass::OnEmergencyUnlockProfileComplete));

	UnlockProfileForWrite(GetProfileGroup().GetLockCode(), Context);
}

void UMcpProfile::OnEmergencyUnlockProfileComplete(const FMcpQueryResult& Response)
{
	bProfileLockOperationPending = false;
	bProfileUnlockOperationPending = false;

	if (Response.bSucceeded)
	{
		UE_LOG(LogProfileSys, Log, TEXT("Emergency Write Lock released for *%s"), *DebugName);
	}
	else
	{
		UE_LOG(LogProfileSys, Log, TEXT("Emergency Profile Write Unlock failed for *%s, error message: %s"), *DebugName, *Response.ErrorMessage.ToString());
	}
}

void UMcpProfile::CheatResetProfile(bool bAllProfiles)
{
	if (bAllProfiles)
	{
		DeleteAllProfiles(FClientUrlContext::Default);
		GetProfileGroup().RefreshAllProfiles();
	}
	else
	{
		DeleteProfile(FClientUrlContext::Default);
		ForceQueryProfile(FMcpQueryComplete());
	}
}

void UMcpProfile::ForceQueryProfile(const FMcpQueryComplete& Callback)
{
	auto& OurProfileGroup = GetProfileGroup();

	if (OurProfileGroup.IsActingAsServer())
	{
		FDedicatedServerUrlContext Context(Callback);
		ForceQueryProfile(Context);
	}
	else
	{
		if (OurProfileGroup.IsLocalPlayer())
		{
			FClientUrlContext Context(Callback);
			ForceQueryProfile(Context);
		}
		else
		{
			FPublicUrlContext Context(Callback);
			ForceQueryProfile(Context);
		}
	}
}

void UMcpProfile::ForceQueryProfile(FBaseUrlContext& Context)
{
	if (FullProfileQueryQueued < 2)
	{
		if (OnlineSubMcp)
		{
			UE_LOG(LogProfileSys, Verbose, TEXT("ForceQueryProfile for %s"), *DebugName);

			++FullProfileQueryQueued;

			Context.SetCallback(FMcpQueryComplete::CreateUObject(this, &UMcpProfile::OnQueryProfileComplete, Context.GetCallback()));

			QueryProfile(Context);
		}
		else
		{
			UE_LOG(LogProfileSys, Warning, TEXT("Unable to query profile due to no Mcp for %s"), *DebugName);

			ProfileRevision = 0;

			++FullProfileQueryQueued;

			OnQueryProfileComplete(FMcpQueryResult(true), Context.GetCallback());
		}
	}
	else
	{
		UE_LOG(LogProfileSys, Display, TEXT("Caught overlapping attempts to query same user's profile, will be called when previous call completes. User %s"), *DebugName);
		PendingForceQueryDelegates.Add(Context.GetCallback());
	}
}

void UMcpProfile::OnQueryProfileComplete(const FMcpQueryResult& Response, FMcpQueryComplete OuterCallback)
{
	if (Response.bSucceeded)
	{
		UE_LOG(LogProfileSys, Verbose, TEXT("OnQueryProfileComplete succeeded for %s HTTP=%d"), *DebugName, Response.HttpResult);
	}
	else
	{
		UE_LOG(LogProfileSys, Warning, TEXT("OnQueryProfileComplete failed for %s HTTP=%d ErrorCode=%s"), *DebugName, Response.HttpResult, *Response.ErrorCode);
	}

	if (ProfileRevision < 0)
	{
		--ProfileRevision;
	}

	check(FullProfileQueryQueued > 0);

	--FullProfileQueryQueued;

	OuterCallback.ExecuteIfBound(Response);

	TArray<FMcpQueryComplete> DelegatesCopy = PendingForceQueryDelegates;
	PendingForceQueryDelegates.Empty();

	for (const FMcpQueryComplete& ExtraDelegate : DelegatesCopy)
	{
		ExtraDelegate.ExecuteIfBound(Response);
	}
}

bool UMcpProfile::CallRemoteFunction(UFunction* Function, void* Parameters, FOutParmRec* OutParms, FFrame* Stack)
{
	if ((Function->FunctionFlags & FUNC_NetRequest))
	{
		return GetProfileGroup().TriggerMcpRpcCommand(Function, Parameters, this);
	}
	return false;
}

int32 UMcpProfile::GetFunctionCallspace(UFunction* Function, void* Parameters, FFrame* Stack)
{
	if (Function->FunctionFlags & FUNC_NetRequest)
	{
		return FunctionCallspace::Remote;
	}

	return FunctionCallspace::Local;
}

void UMcpProfile::HandleMcpResponse(const TSharedPtr<FJsonObject>& JsonPayload, FMcpQueryResult& QueryResult)
{
	int64 OldProfileRevision = ProfileRevision;
	int64 NewProfileRevision = (int64)JsonPayload->GetNumberField(TEXT("profileRevision"));

	if (IsProfileWriteLockHeld())
	{
		if (JsonPayload->HasTypedField<EJson::String>("lockExpiration"))
		{
			const FString ExpirationTimeString(JsonPayload->GetStringField(TEXT("lockExpiration")));
			if (!FDateTime::ParseIso8601(*ExpirationTimeString, ProfileWriteLockExpireTime))
			{
				UE_LOG(LogProfileSys, Error, TEXT("Write Lock expiration time for *%s is junk value '%s'"), *DebugName, *ExpirationTimeString);
			}
		}
		else
		{
			UMcpProfileGroup& MyProfileGroup = GetProfileGroup();

			const bool bLockExpirationValid = ProfileWriteLockExpireTime > 0 && ProfileWriteLockExpireTime > FDateTime::UtcNow();
			if (bLockExpirationValid && !bProfileUnlockOperationPending)
			{
				UE_LOG(LogProfileSys, Error, TEXT("Write Lock unexpectedly released for *%s (lock code was %s)"), *DebugName, *MyProfileGroup.GetLockCode());
			}
			else
			{
				UE_LOG(LogProfileSys, Verbose, TEXT("Write Lock released for *%s as part of response"), *DebugName);
			}

			bProfileWriteLocked = false;
			ProfileWriteLockExpireTime = FDateTime::MinValue();
			MyProfileGroup.RemoveLockedProfile(this);
		}
	}

	if (OldProfileRevision != NewProfileRevision)
	{
		int64 BaseProfileRevision = (int64)JsonPayload->GetNumberField(TEXT("profileChangesBaseRevision"));
		if (BaseProfileRevision < 0)
		{
			BaseProfileRevision = NewProfileRevision - 1;
			UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: Missing new 'profileChangesBaseRevision' key. Assuming base of %lld"), BaseProfileRevision);
		}

		TSet<FString> StatsUpdated;
		TSet<FString> ItemTypesUpdated;
		if (JsonPayload->HasTypedField<EJson::Array>(TEXT("profileChanges")))
		{
			const TArray<TSharedPtr<FJsonValue>>& Changes = JsonPayload->GetArrayField(TEXT("profileChanges"));
			if (Changes.Num() > 0)
			{
				bool bAppliedUpdate = false;
				for (const auto& It : Changes)
				{
					TSharedPtr<FJsonObject> Change = It->AsObject();
					FString ChangeType = Change->GetStringField(TEXT("changeType"));
					if (ChangeType == TEXT("fullProfileUpdate"))
					{
						if (HandleFullProfileUpdate(Change->GetObjectField(TEXT("profile")), &StatsUpdated, &ItemTypesUpdated, NewProfileRevision, OldProfileRevision))
						{
							bAppliedUpdate = true;
							ProfileRevision = NewProfileRevision;
							break;
						}
						else
						{
							UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Received full profile update to revision %lld from MCP but was unable to apply it."), NewProfileRevision);
						}
					}
				}

				if (!bAppliedUpdate)
				{
					if (OldProfileRevision < 0)
					{
						UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Received profile deltas from MCP while in inteterminate state (rev = %lld)"), OldProfileRevision);
						ProfileRevision = -1;
					}
					else if (OldProfileRevision != BaseProfileRevision)
					{
						UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Received profile deltas but was not on the previous revision. Was on %lld but got revision %lld"), OldProfileRevision, NewProfileRevision);
						ProfileRevision = -1;
					}
					else
					{
						ProfileRevision = NewProfileRevision;
					}

					UE_LOG(LogProfileSys, Verbose, TEXT("MCP-Profile: Delta profile update (revision %lld->%lld) for %s."), OldProfileRevision, NewProfileRevision, *DebugName);

					for (const auto& It : Changes)
					{
						TSharedPtr<FJsonObject> Change = It->AsObject();
						FString ChangeType = Change->GetStringField(TEXT("changeType"));
						if (!HandleProfileDeltaCommand(Change, &StatsUpdated, &ItemTypesUpdated, NewProfileRevision, BaseProfileRevision))
						{
							UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Received profile delta %s %lld->%lld from MCP but was unable to apply it."), *ChangeType, BaseProfileRevision, NewProfileRevision);
						}
					}
				}

				if (ProfileRevision < 0)
				{
					ForceQueryProfile(FMcpQueryComplete());
				}
			}
			else
			{
				ProfileRevision = NewProfileRevision;
			}
		}

		if (StatsUpdated.Num() > 0)
		{
			for (const FString& StatName : StatsUpdated)
			{
				const auto* Delegate = StatsChangedMap.Find(StatName);
				if (Delegate)
				{
					Delegate->Broadcast(NewProfileRevision);
				}
			}

			StatsUpdatedDelegate.Broadcast(NewProfileRevision);
		}
		if (ItemTypesUpdated.Num() > 0)
		{
			ItemsUpdatedDelegate.Broadcast(ItemTypesUpdated, NewProfileRevision);
		}
	}

	if (JsonPayload->HasTypedField<EJson::Array>(TEXT("notifications")))
	{
		const TArray<TSharedPtr<FJsonValue>>& Notifications = JsonPayload->GetArrayField(TEXT("notifications"));
		for (const auto& It : Notifications)
		{
			const TSharedPtr<FJsonObject>& Notification = It->AsObject();
			FString PayloadType = Notification->GetStringField(TEXT("type"));
			bool bIsPrimary = Notification->GetBoolField(TEXT("primary"));

			TSharedPtr<FJsonValue> Payload = Notification->TryGetField(TEXT("payload"));
			FOnlineNotification OnlineNote = FOnlineNotification(PayloadType, Payload.IsValid() ? Payload : It);
			OnlineNote.ToUserId = GetProfileGroup().GetGameAccountId().GetUniqueNetId();

			if (bIsPrimary)
			{
				if (!QueryResult.PrimaryNotification.TypeStr.IsEmpty())
				{
					UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Stomping primary notification of type %s with another of type %s (we expect only one primary per response!)."),
					       *QueryResult.PrimaryNotification.TypeStr, *OnlineNote.TypeStr);
				}

				QueryResult.PrimaryNotification = OnlineNote;
			}
			else
			{
				HandleNotificationDelegate.ExecuteIfBound(OnlineNote);
			}
		}
	}
}

static bool CompareEqual(const TMap<FString, TSharedPtr<FJsonValue>>& Lhs, const TMap<FString, TSharedPtr<FJsonValue>>& Rhs)
{
	if (Lhs.Num() != Rhs.Num())
	{
		return false;
	}

	for (const auto& It : Lhs)
	{
		const FString& Key = It.Key;
		const TSharedPtr<FJsonValue>* RhsValue = Rhs.Find(Key);
		if (!RhsValue)
		{
			return false;
		}
		const TSharedPtr<FJsonValue>& LhsValue = It.Value;
		if (LhsValue.IsValid() != RhsValue->IsValid())
		{
			return false;
		}
		if (LhsValue.IsValid())
		{
			if (!FJsonValue::CompareEqual(*LhsValue.Get(), *RhsValue->Get()))
			{
				return false;
			}
		}
	}

	return true;
}

TSharedPtr<const FMcpItem> UMcpProfile::FindItemByTemplate(const FString& TemplateId) const
{
	TArray<TSharedPtr<const FMcpItem>> OutItems;
	GetItemsByType(TemplateId, OutItems);
	if (OutItems.Num() > 0)
	{
		return OutItems[0];
	}
	return TSharedPtr<FMcpItem>();
}

void UMcpProfile::FindItemsByTemplate(const FString& TemplateId, TArray<TSharedPtr<const FMcpItem>>& OutItems) const
{
	OutItems.Empty();
	GetItemsByType(TemplateId, OutItems);
}

bool UMcpProfile::HandleProfileDeltaCommand(const TSharedPtr<FJsonObject>& Change, TSet<FString>* OutStatsUpdated, TSet<FString>* OutItemTypesUpdated, int64 NewProfileRevision, int64 OldProfileRevision)
{
	FString ChangeType = Change->GetStringField(TEXT("changeType"));
	if (ChangeType == TEXT("itemAdded"))
	{
		TSharedPtr<FJsonObject> ItemDef = Change->GetObjectField(TEXT("item"));
		if (ItemDef.IsValid())
		{
			FString ItemId = Change->GetStringField(TEXT("itemId"));
			TSharedPtr<FMcpItem> ItemPtr = ItemsContainer->GetEditableItem(ItemId);
			TSharedRef<FMcpItem> NewItem = ItemPtr.IsValid() ? ItemPtr.ToSharedRef() : MakeShareable(new FMcpItem(ItemId));

			if (NewItem->Initialize(ItemDef.ToSharedRef(), NewProfileRevision, this))
			{
				if (!ItemPtr.IsValid())
				{
					AddItem(NewItem);

					UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s gained %d x %s [%s]"), *DebugName, NewItem->Quantity, *NewItem->TemplateId, *NewItem->InstanceId);
				}
				else
				{
					UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s replaced %d x %s [%s]"), *DebugName, NewItem->Quantity, *NewItem->TemplateId, *NewItem->InstanceId);
				}

				check(OutItemTypesUpdated);
				OutItemTypesUpdated->Add(NewItem->ItemType);
				OutItemTypesUpdated->Add(NewItem->TemplateId);
			}
			else
			{
				UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Unable to add new MCP item [%s] for %s because it did not parse correctly."), *NewItem->InstanceId, *DebugName);
				return false;
			}
		}
		else
		{
			UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: itemAdded for %s did not contain an item JSON entry."), *DebugName);
			return false;
		}
	}
	else if (ChangeType == TEXT("itemRemoved"))
	{
		FString ItemId = Change->GetStringField(TEXT("itemId"));
		TSharedPtr<FMcpItem> ItemPtr = ItemsContainer->GetEditableItem(ItemId);
		if (ItemPtr.IsValid())
		{
			ItemPtr->LastUpdate = NewProfileRevision;

			UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s lost %d x %s"), *DebugName, ItemPtr->Quantity, *ItemPtr->TemplateId);

			if (ItemPtr->Instance)
			{
				IMcpItemAware* ItemAware = Cast<IMcpItemAware>(ItemPtr->Instance);
				if (ItemAware)
				{
					ItemAware->ProcessItemDestroy();
				}
				ItemPtr->Instance = NULL;
			}
			OutItemTypesUpdated->Add(ItemPtr->ItemType);
			OutItemTypesUpdated->Add(ItemPtr->TemplateId);

			RemoveItem(ItemPtr->InstanceId);
		}
		else
		{
			UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Unable to remove MCP item %s from %s because it does not exist in our cache."), *ItemId, *DebugName);
			return false;
		}
	}
	else if (ChangeType == TEXT("itemAttrChanged"))
	{
		FString ItemId = Change->GetStringField(TEXT("itemId"));
		TSharedPtr<FMcpItem> ItemPtr = ItemsContainer->GetEditableItem(ItemId);
		if (ItemPtr.IsValid())
		{
			ItemPtr->LastUpdate = NewProfileRevision;
			FString AttrName = Change->GetStringField(TEXT("attributeName"));

			TSharedPtr<FJsonValue> AttrValue = Change->TryGetField(TEXT("attributeValue"));
			if (AttrValue.IsValid() && AttrValue->IsNull())
			{
				AttrValue.Reset();
			}

			if (AttrValue.IsValid())
			{
				ItemPtr->Attributes.Add(AttrName, AttrValue);

				UE_LOG(LogProfileSys, Verbose, TEXT("MCP-Profile: %s, %s attribute %s changed."), *DebugName, *ItemPtr->TemplateId, *AttrName);
			}
			else
			{
				ItemPtr->Attributes.Remove(AttrName);

				UE_LOG(LogProfileSys, Verbose, TEXT("MCP-Profile: %s, %s attribute %s was removed."), *DebugName, *ItemPtr->TemplateId, *AttrName);
			}

			OutItemTypesUpdated->Add(ItemPtr->ItemType);
			OutItemTypesUpdated->Add(ItemPtr->TemplateId);

			if (ItemPtr->Instance)
			{
				IMcpItemAware* ItemAware = Cast<IMcpItemAware>(ItemPtr->Instance);
				if (ItemAware)
				{
					if (!ItemAware->ProcessAttributeChange(AttrName, AttrValue, NewProfileRevision))
					{
						FString InstanceClassName = ItemPtr->Instance->GetClass()->GetName();
						if (!ItemPtr->InitializeInstance(this, true, true))
						{
							UE_LOG(LogProfileSys, Error, TEXT("Failed to populate item %s of type %s which was mapped to class %s"), *ItemPtr->InstanceId, *ItemPtr->TemplateId, *InstanceClassName);
							ItemPtr->Instance = NULL;
							return false;
						}
					}
				}
			}
		}
		else
		{
			UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Unable to remove MCP item %s from %s because it does not exist in our cache."), *ItemId, *DebugName);
			return false;
		}
	}
	else if (ChangeType == TEXT("itemQuantityChanged"))
	{
		FString ItemId = Change->GetStringField(TEXT("itemId"));
		TSharedPtr<FMcpItem> ItemPtr = ItemsContainer->GetEditableItem(ItemId);
		if (ItemPtr.IsValid())
		{
			ItemPtr->LastUpdate = NewProfileRevision;
			int32 NewQuantity = (int32)Change->GetNumberField(TEXT("quantity"));

			if (NewQuantity >= ItemPtr->Quantity)
			{
				UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s gained %d x %s"), *DebugName, NewQuantity - ItemPtr->Quantity, *ItemPtr->TemplateId);
			}
			else
			{
				UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s lost %d x %s"), *DebugName, ItemPtr->Quantity - NewQuantity, *ItemPtr->TemplateId);
			}

			ItemPtr->Quantity = NewQuantity;

			OutItemTypesUpdated->Add(ItemPtr->ItemType);
			OutItemTypesUpdated->Add(ItemPtr->TemplateId);

			if (ItemPtr->Instance)
			{
				IMcpItemAware* ItemAware = Cast<IMcpItemAware>(ItemPtr->Instance);
				if (ItemAware)
				{
					ItemAware->UpdateQuantity(NewQuantity);
				}
			}
		}
		else
		{
			UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Unable to adjust quantity on MCP item %s from %s because it does not exist in our cache."), *ItemId, *DebugName);
			return false;
		}
	}
	else if (ChangeType == TEXT("statModified"))
	{
		FString StatName = Change->GetStringField(TEXT("name"));
		TSharedPtr<FJsonValue> StatValue = Change->TryGetField(TEXT("value"));
		if (StatValue.IsValid())
		{
			Stats.Add(StatName, StatValue);
			check(OutStatsUpdated);
			OutStatsUpdated->Add(StatName);
		}
		else
		{
			UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: Unable to process statModified change to %s stat %s."), *DebugName, *StatName);
			return false;
		}
	}
	else
	{
		UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: %s Unable to process profile change of type %s."), *DebugName, *ChangeType);
		return false;
	}

	return true;
}

bool UMcpProfile::GenerateProfileDeltaCommand(FMcpProfileChangeRequest& Changes, TSharedPtr<const FMcpItem> OldItem, TSharedPtr<const FMcpItem> NewItem)
{
	bool bChanged = false;

	if (!OldItem.IsValid() && !NewItem.IsValid())
	{
		return false;
	}
	if (!OldItem.IsValid())
	{
		FMcpAddItemRequest AddRequest;
		AddRequest.ItemId = NewItem->InstanceId;
		AddRequest.TemplateId = NewItem->TemplateId;
		AddRequest.Quantity = NewItem->Quantity;
		AddRequest.Attributes.JsonObject = MakeShareable(new FJsonObject());
		AddRequest.Attributes.JsonObject->Values = NewItem->Attributes;

		Changes.AddRequests.Add(AddRequest);

		return true;
	}
	if (!NewItem.IsValid())
	{
		FMcpRemoveItemRequest RemoveRequest;
		RemoveRequest.ItemId = OldItem->InstanceId;

		Changes.RemoveRequests.Add(RemoveRequest);

		return true;
	}

	if (OldItem->InstanceId != NewItem->InstanceId)
	{
		UE_LOG(LogProfileSys, Error, TEXT("UMcpProfile::GenerateProfileDeltaCommand called with non matching items!"));
		return false;
	}

	if (OldItem->Quantity != NewItem->Quantity)
	{
		FMcpChangeQuantityRequest ChangeQuantityRequest;
		ChangeQuantityRequest.ItemId = NewItem->InstanceId;
		ChangeQuantityRequest.DeltaQuantity = NewItem->Quantity - OldItem->Quantity;

		Changes.ChangeQuantityRequests.Add(ChangeQuantityRequest);
		bChanged = true;
	}

	TArray<FString> OldAttributeKeys;
	OldItem->Attributes.GenerateKeyArray(OldAttributeKeys);

	TArray<FString> NewAttributeKeys;
	NewItem->Attributes.GenerateKeyArray(NewAttributeKeys);

	FMcpChangeAttributesRequest ChangeAttributesRequest;
	ChangeAttributesRequest.ItemId = NewItem->InstanceId;
	ChangeAttributesRequest.Attributes.JsonObject = MakeShareable(new FJsonObject());

	for (int32 NewIndex = 0; NewIndex < NewAttributeKeys.Num(); NewIndex++)
	{
		FString AttributeKey = NewAttributeKeys[NewIndex];

		const TSharedPtr<FJsonValue>* OldValue = OldItem->Attributes.Find(AttributeKey);
		const TSharedPtr<FJsonValue>* NewValue = NewItem->Attributes.Find(AttributeKey);

		bool bChangedValue = false;

		if (!OldValue || !OldValue->IsValid())
		{
			if (NewValue && NewValue->IsValid())
			{
				bChangedValue = true;
			}
		}
		else if (NewValue && NewValue->IsValid())
		{
			OldAttributeKeys.Remove(AttributeKey);

			if (!(**NewValue == **OldValue))
			{
				bChangedValue = true;
			}
		}

		if (bChangedValue)
		{
			ChangeAttributesRequest.Attributes.JsonObject->SetField(AttributeKey, *NewValue);

			bChanged = true;
		}
	}

	for (int32 OldIndex = 0; OldIndex < OldAttributeKeys.Num(); OldIndex++)
	{
		FString AttributeKey = OldAttributeKeys[OldIndex];

		const TSharedPtr<FJsonValue>* OldValue = OldItem->Attributes.Find(AttributeKey);

		if (OldValue && OldValue->IsValid())
		{
			ChangeAttributesRequest.Attributes.JsonObject->SetField(AttributeKey, MakeShareable(new FJsonValueNull()));

			bChanged = true;
		}
	}

	if (ChangeAttributesRequest.Attributes.JsonObject->Values.Num() > 0)
	{
		Changes.ChangeAttributesRequests.Add(ChangeAttributesRequest);
	}

	return bChanged;
}

bool UMcpProfile::BuildProfileChanges(FMcpProfileChangeRequest& Changes, TSet<class IMcpItemAware*>& ItemInstances, TMap<FString, TSharedPtr<FJsonValue>>& ChangedStats)
{
	TSet<IMcpItemAware*> ProcessedInstances;

	bool bChanged = false;

	Changes.BaseProfileRevision = ProfileRevision;

	if (Changes.BaseProfileRevision == -1)
	{
		Changes.BaseProfileRevision = 1;
	}

	for (const auto& It : ItemsContainer->GetAllItems())
	{
		const FMcpItem& Item = It.Value.Get();
		IMcpItemAware* Instance = Cast<IMcpItemAware>(Item.Instance);

		if (Instance && ItemInstances.Contains(Instance))
		{
			ProcessedInstances.Add(Instance);

			if (Instance->HasPendingPersistentChanges())
			{
				TSharedPtr<FMcpItem> NewItem = Instance->CreateMcpItem();

				if (NewItem.IsValid())
				{
					if (GenerateProfileDeltaCommand(Changes, It.Value, NewItem))
					{
						bChanged = true;
					}
				}
				Instance->MarkPersistentChangesResolved();
			}
		}
		else if (Instance)
		{
			if (GenerateProfileDeltaCommand(Changes, It.Value, NULL))
			{
				bChanged = true;
			}
		}
	}

	TSet<IMcpItemAware*> NewInstances = ItemInstances.Difference(ProcessedInstances);

	for (auto Instance : NewInstances)
	{
		if (Instance)
		{
			TSharedPtr<FMcpItem> NewItem = Instance->CreateMcpItem();

			if (NewItem.IsValid())
			{
				if (GenerateProfileDeltaCommand(Changes, NULL, NewItem))
				{
					bChanged = true;
				}

				Instance->MarkPersistentChangesResolved();
			}
		}
	}

	for (auto NewStat : ChangedStats)
	{
		bool bStatChanged = false;
		TSharedPtr<FJsonValue>* OldStatValue = Stats.Find(NewStat.Key);

		if (!OldStatValue)
		{
			bStatChanged = true;
		}
		else if (OldStatValue->IsValid() != NewStat.Value.IsValid())
		{
			bStatChanged = true;
		}
		else if (OldStatValue->IsValid() && NewStat.Value.IsValid())
		{
			if (!(*OldStatValue->Get() == *NewStat.Value.Get()))
			{
				bStatChanged = true;
			}
		}

		if (bStatChanged)
		{
			FJsonObjectWrapper ChangeStatRequest;
			ChangeStatRequest.JsonObject = MakeShareable(new FJsonObject());
			ChangeStatRequest.JsonObject->SetStringField(TEXT("statName"), NewStat.Key);
			ChangeStatRequest.JsonObject->SetField(TEXT("statValue"), NewStat.Value);

			Changes.ChangeStatRequests.Add(ChangeStatRequest);
			bChanged = true;
		}
	}

	return bChanged;
}

bool UMcpProfile::HandleFullProfileUpdate(const TSharedPtr<FJsonObject>& ProfileObj, TSet<FString>* OutStatsUpdated, TSet<FString>* OutItemTypesUpdated, int64 NewProfileRevision, int64 OldProfileRevision)
{
	if (!ProfileObj.IsValid())
	{
		UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: Missing profile object in JSON for %s"), *DebugName);
		return false;
	}

	check(OutItemTypesUpdated);
	TSet<FString>& ItemTypesUpdated = *OutItemTypesUpdated;

	FString ProfileVersion = ProfileObj->GetStringField(TEXT("version"));
	int32 WipeNumber = ProfileObj->GetIntegerField(TEXT("wipeNumber"));
	UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: Full profile update (rev=%lld, version=%s@w=%d) for %s."), NewProfileRevision, *ProfileVersion, WipeNumber, *DebugName);

	double StatsUpdateStart = FPlatformTime::Seconds();
	const TSharedPtr<FJsonObject>& StatsContainerObj = ProfileObj->GetObjectField(TEXT("stats"));
	const TSharedPtr<FJsonObject>& StatsObj = StatsContainerObj->GetObjectField(TEXT("attributes"));
	TMap<FString, TSharedPtr<FJsonValue>>& NewStats = StatsObj->Values;
	if (!CompareEqual(NewStats, Stats))
	{
		check(OutStatsUpdated);
		for (const auto& It : NewStats)
		{
			OutStatsUpdated->Add(It.Key);
		}
		for (const auto& It : Stats)
		{
			OutStatsUpdated->Add(It.Key);
		}

		Stats = NewStats;
		if (NewProfileRevision >= 0)
		{
			UE_LOG(LogProfileSys, Verbose, TEXT("MCP-Profile: updated account stats for %s"), *DebugName);
		}
	}

	TSet<FString> UntouchedItems;
	for (const auto& It : ItemsContainer->GetAllItems())
	{
		UntouchedItems.Add(It.Key);
	}

	double ItemsUpdateStart = FPlatformTime::Seconds();
	const TSharedPtr<FJsonObject>& ItemsObj = ProfileObj->GetObjectField(TEXT("items"));
	for (const auto& It : ItemsObj->Values)
	{
		const TSharedPtr<FJsonObject>& ItemDef = It.Value->AsObject();

		if (UntouchedItems.Remove(It.Key) > 0)
		{
			TSharedPtr<FMcpItem> Item = ItemsContainer->GetEditableItem(It.Key);

			if (Item.IsValid())
			{
				if (Item->TemplateId != ItemDef->GetStringField(TEXT("templateId")))
				{
					ItemTypesUpdated.Add(Item->ItemType);
					ItemTypesUpdated.Add(Item->TemplateId);

					FString OldTemplateId = Item->TemplateId;
					if (Item->Initialize(ItemDef.ToSharedRef(), NewProfileRevision, this))
					{
						UE_LOG(LogProfileSys, Warning, TEXT("MCP-Profile: %s recreated %d x %s (template change from %s)"), *DebugName, Item->Quantity, *Item->TemplateId, *OldTemplateId);

						ItemTypesUpdated.Add(Item->ItemType);
						ItemTypesUpdated.Add(Item->TemplateId);
					}
					else
					{
						UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: %s, %s changed template type but was unable to parse. Removing item %s."), *DebugName, *OldTemplateId, *It.Key);
						Item->Instance = NULL;

						RemoveItem(Item->InstanceId);
					}
				}
				else
				{
					TMap<FString, TSharedPtr<FJsonValue>>& NewAttributes = ItemDef->GetObjectField(TEXT("attributes"))->Values;
					if (!CompareEqual(NewAttributes, Item->Attributes))
					{
						UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s, %s attributes were updated."), *DebugName, *Item->TemplateId);

						Item->LastUpdate = NewProfileRevision;
						Item->Attributes = NewAttributes;

						ItemTypesUpdated.Add(Item->ItemType);
						ItemTypesUpdated.Add(Item->TemplateId);

						if (Item->Instance)
						{
							IMcpItemAware* ItemAware = Cast<IMcpItemAware>(Item->Instance);
							if (ItemAware)
							{
								if (!ItemAware->PopulateFromMcpItem(*Item))
								{
									UE_LOG(LogProfileSys, Error, TEXT("Failed to populate item %s of type %s which was mapped to class %s"), *Item->InstanceId, *Item->TemplateId, *Item->Instance->GetClass()->GetName());
									Item->Instance = NULL;
								}
							}
						}
					}

					int32 NewQuantity = (int32)ItemDef->GetNumberField(TEXT("quantity"));
					if (Item->Quantity != NewQuantity)
					{
						if (NewQuantity >= Item->Quantity)
						{
							UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s gained %d x %s"), *DebugName, NewQuantity - Item->Quantity, *Item->TemplateId);
						}
						else
						{
							UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s lost %d x %s"), *DebugName, Item->Quantity - NewQuantity, *Item->TemplateId);
						}

						Item->LastUpdate = NewProfileRevision;
						Item->Quantity = NewQuantity;

						ItemTypesUpdated.Add(Item->ItemType);
						ItemTypesUpdated.Add(Item->TemplateId);

						if (Item->Instance)
						{
							IMcpItemAware* ItemAware = Cast<IMcpItemAware>(Item->Instance);
							if (ItemAware)
							{
								ItemAware->UpdateQuantity(NewQuantity);
							}
						}
					}
				}
			}
		}
		else
		{
			TSharedRef<FMcpItem> NewItem = MakeShareable(new FMcpItem(It.Key));
			if (NewItem->Initialize(ItemDef.ToSharedRef(), NewProfileRevision, this))
			{
				AddItem(NewItem);

				if (OldProfileRevision >= 0)
				{
					UE_LOG(LogProfileSys, Log, TEXT("MCP-Profile: %s gained %d x %s"), *DebugName, NewItem->Quantity, *NewItem->TemplateId);
				}

				ItemTypesUpdated.Add(NewItem->ItemType);
				ItemTypesUpdated.Add(NewItem->TemplateId);
			}
			else
			{
				UE_LOG(LogProfileSys, Error, TEXT("MCP-Profile: Unable to add new MCP item for %s because it did not parse correctly."), *DebugName);
			}
		}
	}

	double DestroyUntouchedStart = FPlatformTime::Seconds();
	for (const auto& It : UntouchedItems)
	{
		TSharedPtr<FMcpItem> Item = ItemsContainer->GetEditableItem(*It);
		if (Item.IsValid())
		{
			if (Item->LastUpdate != INDEX_NONE)
			{
				ItemsContainer->RemoveItem(*It);
				Item->LastUpdate = NewProfileRevision;
				if (Item->Instance)
				{
					IMcpItemAware* ItemAware = Cast<IMcpItemAware>(Item->Instance);
					if (ItemAware)
					{
						ItemAware->ProcessItemDestroy();
					}
					Item->Instance = NULL;
				}
				ItemTypesUpdated.Add(Item->ItemType);
				ItemTypesUpdated.Add(Item->TemplateId);
			}
		}
	}

	double EndTime = FPlatformTime::Seconds();
	UE_LOG(LogProfileSys, Display, TEXT("HandleFullProfileUpdate Complete:"));
	UE_LOG(LogProfileSys, Display, TEXT("\tTotalTime: %0.2f"), EndTime - StatsUpdateStart);
	UE_LOG(LogProfileSys, Display, TEXT("\tStatUpdate: %0.2f"), ItemsUpdateStart - StatsUpdateStart);
	UE_LOG(LogProfileSys, Display, TEXT("\tItemUpdate: %0.2f"), DestroyUntouchedStart - ItemsUpdateStart);
	UE_LOG(LogProfileSys, Display, TEXT("\tDestroyOld: %0.2f"), EndTime - DestroyUntouchedStart);

	return true;
}

void UMcpProfile::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	UMcpProfile* This = CastChecked<UMcpProfile>(InThis);
	for (auto& It : This->ItemsContainer->GetAllItems())
	{
		UObject*& Instance = It.Value->Instance;
		if (Instance)
		{
			Collector.AddReferencedObject(Instance, This);
		}
	}
	for (auto& It : This->ClassMap)
	{
		UClass*& ClassRef = It.Value;
		Collector.AddReferencedObject(ClassRef, This);
	}
}

const TSet<FString>* UMcpProfile::GetItemsByType(const FString& ItemTypeOrTemplateId) const
{
	return ItemsContainer->GetItemsByType(ItemTypeOrTemplateId);
}

void UMcpProfile::GetItemsByType(const FString& ItemTypeOrTemplateId, TArray<TSharedPtr<const FMcpItem>>& OutItems) const
{
	ItemsContainer->GetItemsByType(ItemTypeOrTemplateId, OutItems);
}

void UMcpProfile::AddItem(const TSharedRef<FMcpItem>& ItemToAdd)
{
	ItemsContainer->AddItem(ItemToAdd);
	ItemToAdd->PostAdd();
}

bool UMcpProfile::RemoveItem(FString ItemId)
{
	return ItemsContainer->RemoveItem(ItemId);
}

void UMcpProfile::SetShouldCreateInstances(bool InShouldCreateInstances)
{
	if (InShouldCreateInstances != bShouldCreateInstances)
	{
		bShouldCreateInstances = InShouldCreateInstances;

		for (const auto& It : ItemsContainer->GetAllItems())
		{
			It.Value->InitializeInstance(this, bShouldCreateInstances, false);
		}
	}
}

void UMcpProfile::SetProfileRevision(int64 NewRevision)
{
	ProfileRevision = NewRevision;
}

UObject* UMcpProfile::CreateItemInstance(UClass* InstanceClass, FString InstanceId)
{
	UObject* Instance = NewObject<UObject>(this, InstanceClass);
	return Instance;
}

void UMcpProfile::ItemPostLoad(FMcpItem* Item) {}

bool UMcpProfile::PrepareRpcCommand(const FString& CommandName, const TSharedRef<IHttpRequest>& HttpRequest, const TSharedRef<FJsonObject>& JsonObject)
{
	FString JsonStr;

	TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&JsonStr);
	bool bResult = FJsonSerializer::Serialize(JsonObject, JsonWriter);
	JsonWriter->Close();
	if (!bResult)
	{
		return false;
	}

	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetContentAsString(JsonStr);
	return true;
}

void UMcpProfile::PrepareHttpRequest(const TSharedRef<IHttpRequest>& HttpRequest)
{
	int32 QueryPos = 0;
	FString Url = HttpRequest->GetURL();
	if (Url.FindChar(TCHAR('?'), QueryPos))
	{
		Url = FString::Printf(TEXT("%s&rvn=%lld"), *Url, GetProfileRevision());
	}
	else
	{
		Url = FString::Printf(TEXT("%s?rvn=%lld"), *Url, GetProfileRevision());
	}
	HttpRequest->SetURL(Url);
}

//////////////////////////////////////////
// FMcpItem

bool FMcpItem::Initialize(const TSharedRef<FJsonObject>& JsonObject, int64 ProfileRevision, class UMcpProfile* InOwningProfile)
{
	LastUpdate = ProfileRevision;

	TemplateId = JsonObject->GetStringField(TEXT("templateId"));
	Quantity = JsonObject->GetNumberField(TEXT("quantity"));
	Attributes = JsonObject->GetObjectField(TEXT("attributes"))->Values;
	OwningProfile = InOwningProfile;

	int32 Position = INDEX_NONE;
	if (TemplateId.FindChar(TCHAR('.'), Position) || TemplateId.FindChar(TCHAR(':'), Position))
	{
		ItemType = TemplateId.Left(Position);
	}
	else
	{
		ItemType = TemplateId;
	}

	InOwningProfile->ItemPostLoad(this);

	return InitializeInstance(InOwningProfile, InOwningProfile->bShouldCreateInstances, true);
}

bool FMcpItem::InitializeInstance(class UMcpProfile* InOwningProfile, bool bCreateInstance, bool bForceReinitialize)
{
	UClass* InstanceClass = InOwningProfile->ClassMap.FindRef(TemplateId);
	if (!InstanceClass)
	{
		InstanceClass = InOwningProfile->ClassMap.FindRef(ItemType);
	}

	if (InstanceClass && bCreateInstance)
	{
		if (!Instance || Instance->GetClass() != InstanceClass)
		{
			bForceReinitialize = true;
			Instance = InOwningProfile->CreateItemInstance(InstanceClass, InstanceId);
		}

		IMcpItemAware* ItemAware = Cast<IMcpItemAware>(Instance);
		if (ItemAware && bForceReinitialize)
		{
			if (!ItemAware->PopulateFromMcpItem(*this))
			{
				UE_LOG(LogProfileSys, Error, TEXT("Failed to populate item %s of type %s which was mapped to class %s"), *InstanceId, *TemplateId, *InstanceClass->GetName());
				Instance = NULL;

				return false;
			}
		}
	}
	else
	{
		Instance = NULL;
	}

	return true;
}

void FMcpItem::PostAdd()
{
	IMcpItemAware* ItemAware = Cast<IMcpItemAware>(Instance);
	if (ItemAware)
	{
		ItemAware->PostAdd();
	}
}

bool FMcpItem::ConvertToJson(TSharedRef<FJsonObject>& JsonObject) const
{
	JsonObject->SetStringField(TEXT("templateId"), TemplateId);
	JsonObject->SetNumberField(TEXT("quantity"), Quantity);

	TSharedRef<FJsonObject> AttributeObject = MakeShareable(new FJsonObject());
	AttributeObject->Values = Attributes;
	JsonObject->SetObjectField(TEXT("attributes"), AttributeObject);

	return true;
}

TSharedPtr<FJsonValue> FMcpItem::GetAttribute(const FString& Key) const
{
	const TSharedPtr<FJsonValue>* Value = Attributes.Find(Key);
	return Value != nullptr ? *Value : TSharedPtr<FJsonValue>();
}

double FMcpItem::GetAttributeAsNumber(const FString& Key, double Default) const
{
	TSharedPtr<FJsonValue> Attr = GetAttribute(Key);
	return Attr.IsValid() ? Attr->AsNumber() : Default;
}

int32 FMcpItem::GetAttributeAsInteger(const FString& Key, int32 Default) const
{
	TSharedPtr<FJsonValue> Attr = GetAttribute(Key);
	return Attr.IsValid() ? (int32)Attr->AsNumber() : Default;
}

FString FMcpItem::GetAttributeAsString(const FString& Key, const FString& Default) const
{
	TSharedPtr<FJsonValue> Attr = GetAttribute(Key);
	return Attr.IsValid() ? Attr->AsString() : Default;
}

bool FMcpItem::GetAttributeAsBool(const FString& Key, bool Default) const
{
	TSharedPtr<FJsonValue> Attr = GetAttribute(Key);
	return Attr.IsValid() ? Attr->AsBool() : Default;
}

#undef LOCTEXT_NAMESPACE
