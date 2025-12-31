// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpProfileBase.h"

#include "Engine/DataTable.h"
#include "UtMcpDefinition.h"

#include "UTMcpProfile.generated.h"

UCLASS(BlueprintType, config = Game)
class UTMCPPROFILE_API UUtMcpProfile : public UUtMcpProfileBase
{
	GENERATED_UCLASS_BODY()

public:
	UFUNCTION(ServiceRequest(MCP))
	void GrantXP(int32 xpAmount, UPARAM(NotReplicated) FDedicatedServerUrlContext Context = FDedicatedServerUrlContext::Default);

	UFUNCTION(ServiceRequest(MCP))
	void SetAvatarAndFlag(const FString& newAvatar, const FString& newFlag, UPARAM(NotReplicated) FClientUrlContext Context = FClientUrlContext::Default);

	UFUNCTION(ServiceRequest(MCP))
	void SetStars(int32 newGoldStars, int32 newBlueStars, UPARAM(NotReplicated) FClientUrlContext Context = FClientUrlContext::Default);

	UFUNCTION(ServiceRequest(MCP))
	void CheckForStuff(UPARAM(NotReplicated) FClientUrlContext Context = FClientUrlContext::Default);

	int32 GetXP() const
	{
		TSharedPtr<const FJsonValue> Value = GetStat(TEXT("XP"));
		return Value.IsValid() ? int32(FMath::Min<int64>(int64(Value->AsNumber()), MAX_int32)) : 0;
	}

	FName GetAvatar() const
	{
		TSharedPtr<const FJsonValue> Value = GetStat(TEXT("Avatar"));
		return Value.IsValid() ? FName(*Value->AsString()) : FName(TEXT("UT.Avatar.0"));
	}

	FName GetCountryFlag() const
	{
		TSharedPtr<const FJsonValue> Value = GetStat(TEXT("CountryFlag"));
		return Value.IsValid() ? FName(*Value->AsString()) : FName(TEXT("Unreal"));
	}

	int32 GetChallengeStars(FName StarType)
	{
		TSharedPtr<const FJsonValue> Value = GetStat(StarType == FName(TEXT("REWARD_BlueStars")) ? TEXT("BlueStars") : TEXT("GoldStars"));
		return Value.IsValid() ? int32(FMath::Min<int64>(int64(Value->AsNumber()), MAX_int32)) : 0;
	}

protected:
	virtual void Initialize(UMcpProfileGroup* ProfileGroup, const FString& ProfileId) override;
};
