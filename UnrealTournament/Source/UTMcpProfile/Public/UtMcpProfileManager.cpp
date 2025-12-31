// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UTMcpProfile.h"
#include "UtMcpProfileManager.h"
#include "UtMcpProfileGroup.h"

UUtMcpProfileBase* UUtMcpProfileManager::GetMcpProfile(EUtMcpProfile::Type ProfileType)
{
	if (ActiveProfiles.Num() == 0)
	{
		return nullptr;
	}

	UUtMcpProfileBase* ActiveProfile = ActiveProfiles[ProfileType];
	if (ActiveProfile == nullptr)
	{
		UE_LOG(LogUTProfile, Warning, TEXT("UUtMcpProfileManager::GetMcpProfile - Profile %s - If running game on Mcp, this should not happen, please report."), *EUtMcpProfile::ToString(ProfileType));
		ActiveProfile = CreateProfile(ProfileType, 0, false);
	}

	return ActiveProfile;
}

UUtMcpProfileBase* UUtMcpProfileManager::CreateProfile(EUtMcpProfile::Type ProfileType, int32 Index, bool bReplaceExisting/*=false*/)
{
	FString ProfileName = EUtMcpProfile::ToProfileId(ProfileType, Index);
	UUtMcpProfileBase* Profile = nullptr;
	switch (ProfileType)
	{
	case EUtMcpProfile::Profile:
		Profile = ProfileGroup->AddProfile<UUtMcpProfile>(ProfileName, bReplaceExisting);
		break;
	default:
		check(false);
		break;
	}
	if (Profile)
	{
		Profile->ProfileManager = this;
	}
	return Profile;
}

FString UUtMcpProfileManager::GetAccountId()
{
	if (McpGameAccountId.IsValid())
	{
		return McpGameAccountId->ToString();
	}
	return FString();
}

void UUtMcpProfileManager::Init(TSharedPtr<const FUniqueNetId> GameAccountId, TSharedPtr<const FUniqueNetId> CredentialsAccountId, const FString& DisplayName, const FUtMcpRequestComplete& Callback)
{
	this->McpGameAccountId = GameAccountId;

	ProfileGroup = CreateProfileGroup(McpGameAccountId, CredentialsAccountId, false, true);
	ProfileGroup->SetPlayerName(DisplayName);

	if (GameAccountId != CredentialsAccountId)
	{
		ProfileGroup->SetCredentialsAccountId(FUniqueNetIdWrapper(CredentialsAccountId));
		bIsSharedAccount = true;
	}
	else
	{
		bIsSharedAccount = false;
	}

	if (GameAccountId.IsValid() || CredentialsAccountId.IsValid())
	{
		ActiveProfiles.Empty();
		ActiveProfiles.AddZeroed(EUtMcpProfile::MAX);
		CreateAndQueryProfile(EUtMcpProfile::Profile, Callback);
		if (!bIsSharedAccount) {}

		bMcpProfileValid = true;
		bOfflineMode = false;
	}
	else
	{
		bMcpProfileValid = false;
	}
}

void UUtMcpProfileManager::CreateAndQueryProfile(EUtMcpProfile::Type ProfileType, const FUtMcpRequestComplete& Callback)
{
	check(ActiveProfiles[ProfileType] == nullptr);
	UUtMcpProfileBase* NewProfile = CreateProfile(ProfileType, 0, true);
	ActiveProfiles[ProfileType] = NewProfile;
	RefreshActiveProfile(ProfileType, Callback);
}

void UUtMcpProfileManager::RefreshActiveProfile(EUtMcpProfile::Type ProfileType, const FUtMcpRequestComplete& Callback)
{
	++ProfileRequestsInFlight;
	UUtMcpProfileBase* Profile = ActiveProfiles[ProfileType];
	FUtUrlContext Context(*this, FMcpQueryComplete::CreateUObject(this, &ThisClass::OnMcpRpcComplete, Callback, true));
	Profile->ForceQueryProfile(Context.GetContext());
}

void UUtMcpProfileManager::OnMcpRpcComplete(const FMcpQueryResult& Result, FUtMcpRequestComplete Callback, bool bIsRequired)
{
	check(ProfileRequestsInFlight > 0);
	--ProfileRequestsInFlight;

	FText McpErrorMessage;

	if (bIsRequired)
	{
		bMcpProfileValid = Result.bSucceeded;
		if (!Result.bSucceeded)
		{
			McpErrorMessage = Result.ErrorMessage;
		}
	}

	if (ProfileRequestsInFlight <= 0)
	{
		UUtMcpProfile* McpProfile = GetMcpProfileAs<UUtMcpProfile>(EUtMcpProfile::Profile);
		TSharedPtr<const FJsonValue> DisplayNameValue = McpProfile->GetStat("displayName");
		FString PlayerName;;
		if (!DisplayNameValue.IsValid() || DisplayNameValue->AsString().IsEmpty())
		{
			PlayerName = ProfileGroup->GetPlayerName();
		}
		else
		{
			PlayerName = DisplayNameValue->AsString();
		}

		if (bMcpProfileValid)
		{
			McpErrorMessage = FText::FromString(PlayerName);
		}

		Callback.ExecuteIfBound(bMcpProfileValid, McpErrorMessage);
	}
}
