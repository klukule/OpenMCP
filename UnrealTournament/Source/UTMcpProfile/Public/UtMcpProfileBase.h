// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpProfile.h"
#include "UtMcpTypes.h"
#include "UtMcpItem.h"
#include "UtMcpProfileBase.generated.h"

class UUtMcpProfileManager;

UCLASS(config = Game)
class UTMCPPROFILE_API UUtMcpProfileBase : public UMcpProfile
{
	GENERATED_UCLASS_BODY()
public:
	template <typename USTRUCT_T>
	static bool ExtractNotification(const FOnlineNotification& Notification, USTRUCT_T& NotificationOut)
	{
		const UStruct* TheStruct = USTRUCT_T::StaticStruct();
		if (FString::Printf(TEXT("%sNotification"), *Notification.TypeStr) != TheStruct->GetName() || !Notification.Payload.IsValid() || Notification.Payload->Type != EJson::Object)
		{
			return false;
		}
		return JsonObjectToUStructInternal(Notification.Payload->AsObject().ToSharedRef(), TheStruct, &NotificationOut);
	}

	UObject* GetItemTemplateObject(UClass* TemplateClass, const FString& TemplateID) const;

	template <class CLASS_T>
	const CLASS_T* GetUtItemByMcpId(const FString& McpId) const
	{
		TSharedPtr<const FMcpItem> Item = GetItem(McpId);
		if (Item.IsValid())
		{
			CLASS_T* Instance = Cast<CLASS_T>(Item->Instance);
			if (Instance && (UUtMcpItem*)Instance->IsValidMcpItem())
			{
				return Instance;
			}
		}
		return nullptr;
	}

	template <class CLASS_T>
	void GetItemsOfType(TArray<CLASS_T*>& Result) const
	{
		TArray<UObject*> Found;
		GetItemsByTemplateType(Found, CLASS_T::TemplateType());
		Result.Reserve(Result.Num() + Found.Num());
		for (UObject* Item : Found)
		{
			CLASS_T* CastItem = Cast<CLASS_T>(Item);
			if (CastItem)
			{
				Result.Add(CastItem);
			}
		}
	}

	template <class CLASS_T>
	const CLASS_T* GetUtItemByTemplateId(const FString& TemplateId) const
	{
		TSharedPtr<const FMcpItem> McpItem = FindItemByTemplate(TemplateId);
		if (McpItem.IsValid())
		{
			CLASS_T* Instance = Cast<CLASS_T>(McpItem->Instance);
			if (Instance && (UUtMcpItem*)Instance->IsValidMcpItem())
			{
				return Instance;
			}
		}
		return nullptr;
	}

	template <class CLASS_T>
	void GetItemsOfTypeTemplateId(TArray<CLASS_T*>& Result, const FString TemplateId) const
	{
		TArray<UObject*> Found;
		GetItemsByTemplateType(Found, CLASS_T::TemplateType());
		Result.Reserve(Result.Num() + Found.Num());
		for (UObject* Item : Found)
		{
			CLASS_T* CastItem = Cast<CLASS_T>(Item);
			if (CastItem != NULL && CastItem->GetTemplateId() == TemplateId)
			{
				Result.Add(CastItem);
			}
		}
	}

	void GetItemsByTemplateType(TArray<UObject*>& Result, const FString& TemplateType) const;
	void GetItemsByTemplateType(TArray<TSharedRef<const FMcpItem>>& Result, const FString& TemplateType) const;

	UUtMcpProfileManager& GetProfileManager() const { return *ProfileManager; }

public:
	bool IsSharedProfile() const;

	bool OwnsItemFor(const FString& Path, int32 VariantId = 0) const;

protected:
	static bool JsonObjectToUStructInternal(const TSharedRef<FJsonObject>& JsonObject, const UStruct* StructDefinition, void* OutStruct);

	virtual void Initialize(UMcpProfileGroup* ProfileGroup, const FString& ProfileId) override;

	EUtMcpProfile::Type ProfileType;

	UPROPERTY()
	TWeakObjectPtr<UUtMcpProfileManager> ProfileManager;

	void ResetAccount_HttpRequestComplete(TSharedRef<class FHttpRetrySystem::FRequest>& HttpRequest, bool bSucceeded, FMcpQueryComplete Callback);

	virtual void ItemPostLoad(FMcpItem* Item) override;
	virtual UObject* CreateItemInstance(UClass* InstanceClass, FString InstanceId) override;

	friend class UUtMcpProfileManager;
};
