// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpItem.h"
#include "UtMcpTokenDefinition.h"
#include "McpProfile.h"
#include "UtMcpTokenItem.generated.h"


UCLASS()
class UTMCPPROFILE_API UUtMcpTokenItem : public UUtMcpItem
{
	GENERATED_UCLASS_BODY()
	UFUNCTION(BlueprintCallable, Category = "Currency")
	UUtMcpTokenDefinition* GetInternalData() const;

	const UUtMcpTokenDefinition* GetCurrencyDefinition() const { return GetItemDefinitionClass<const UUtMcpTokenDefinition>(); }
};
