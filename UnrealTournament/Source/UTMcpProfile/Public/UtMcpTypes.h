// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreUObject.h"
#include "EngineDefines.h"
#include "EngineSettings.h"
#include "EngineStats.h"
#include "EngineLogs.h"
#include "EngineGlobals.h"
#include "Engine/EngineBaseTypes.h"
#include "Json.h"
#include "McpProfile.h"
#include "McpProfileGroup.h"

DEFINE_LOG_CATEGORY_STATIC(LogUTProfile, Log, All);

DECLARE_DELEGATE_TwoParams(FUtMcpRequestComplete, bool, const FText&);

#define UtEnum2String(TYPE,VAL) *(UEnum::GetValueAsString(TEXT("/Script/UTMcpProfile.") TEXT(#TYPE), (TYPE::Type)(VAL)))

UENUM(BlueprintType)
namespace EUtMcpProfile
{
	enum Type
	{
		None,
		Profile,
		MAX UMETA(hidden)
	};
}

ENUM_RANGE_BY_COUNT(EUtMcpProfile::Type, EUtMcpProfile::Type::MAX)

namespace EUtMcpProfile
{
	extern TEnumRange<Type> Range;
	extern UTMCPPROFILE_API FString ToString(Type ProfileType);
	extern UTMCPPROFILE_API FString ToProfileId(Type ProfileType, int32 index);
}

UENUM(BlueprintType)
enum class EUtBoostType : uint8
{
	XP,
	TimeCurrency,
	XPWinCount,
	TimeCurrencyWinCount
};

UENUM(BlueprintType)
enum class EUTItemRarity : uint8
{
	Basic,
	Common,
	Rare,
	UltraRare,
	EpicMegaRare
};

UENUM(BlueprintType)
enum class EUtItemType : uint8
{
	Card,
	CardPack,
	GiftBox,
	Currency,
	Taunt,
	Skin,
	WeaponSkin,
	Token,
	CodeToken,
	Item,
	Boost,

	Max_None UMETA(DisplayName = "None")
};

UENUM()
namespace EUTObjectLibrary
{
	enum Type
	{
		BoostData,
		CardData,
		CardPackData,
		GiftBoxData,
		SkinData,
		TokenData,
		CodeTokenData,
		ItemData,

		Max_None
	};
}

static FORCEINLINE EUtItemType EUtItemType_GetTemplateType(EUtItemType ItemType)
{
	return ItemType;
}

FString UTMCPPROFILE_API EUtItemType_ToString(EUtItemType ItemType);
