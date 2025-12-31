// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "JsonObjectConverter.h"

namespace EUtMcpProfile
{
	TEnumRange<Type> Range;

	FString ToString(Type ProfileType)
	{
		return UtEnum2String(EUtMcpProfile, ProfileType);
	}

	FString ToProfileId(Type ProfileType, int32 Index)
	{
		FString Result = FString::Printf(TEXT("%s%d"), *ToString(ProfileType), Index);
		return FJsonObjectConverter::StandardizeCase(Result);
	}
}
