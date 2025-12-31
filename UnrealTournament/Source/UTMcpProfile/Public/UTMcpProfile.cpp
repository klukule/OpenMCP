// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UTMcpProfile.h"

UUtMcpProfile::UUtMcpProfile(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

void UUtMcpProfile::Initialize(UMcpProfileGroup* InProfileGroup, const FString& InProfileId)
{
	Super::Initialize(InProfileGroup, InProfileId);
}
