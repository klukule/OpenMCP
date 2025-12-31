// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpProfileManager.h"
#include "UtMcpTypes.h"
#include "UtMcpProfileBase.h"
#include "UtMcpProfileManager.generated.h"

UCLASS(BlueprintType)
class UTMCPPROFILE_API UUtMcpProfileManager : public UMcpProfileManager
{
	GENERATED_BODY()

public:

	void Init(TSharedPtr<const FUniqueNetId> GameAccountId, TSharedPtr<const FUniqueNetId> CredentialsAccountId, const FString& DisplayName, const FUtMcpRequestComplete& Callback);

	UUtMcpProfileBase* GetMcpProfile(EUtMcpProfile::Type ProfileType);
	
	template<class McpProfileClass>
	McpProfileClass* GetMcpProfileAs(EUtMcpProfile::Type ProfileType)
	{
		UUtMcpProfileBase* McpProfile = UUtMcpProfileManager::GetMcpProfile(ProfileType);
		McpProfileClass* ActiveProfile = Cast<McpProfileClass>(McpProfile);
		
		return ActiveProfile;
	}

	FString GetAccountId();
	bool IsSharedAccount() const { return bIsSharedAccount; }

	UMcpProfileGroup* GetMcpProfileGroup() const { return ProfileGroup; }

private:
	bool bOfflineMode;

	UPROPERTY()
	bool bMcpProfileValid;
	
	UPROPERTY()
	bool bIsSharedAccount;

	UPROPERTY()
	int32 ProfileRequestsInFlight;

	UPROPERTY()
	UMcpProfileGroup* ProfileGroup;

	TSharedPtr<const FUniqueNetId> McpGameAccountId;

	UPROPERTY()
	TArray<UUtMcpProfileBase*> ActiveProfiles;

	void OnMcpRpcComplete(const FMcpQueryResult& Result, FUtMcpRequestComplete Callback, bool bIsRequired);

	void OnPrimaryProfilesComplete(const FMcpQueryResult& Result, FUtMcpRequestComplete Callback);

	UUtMcpProfileBase* CreateProfile(EUtMcpProfile::Type ProfileType, int32 Index, bool bReplaceExisting = false);

	void CreateAndQueryProfile(EUtMcpProfile::Type ProfileType, const FUtMcpRequestComplete& Callback);


public:
	void RefreshActiveProfile(EUtMcpProfile::Type ProfileType, const FUtMcpRequestComplete& Callback);

};