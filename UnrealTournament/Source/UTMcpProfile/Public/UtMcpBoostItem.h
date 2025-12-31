// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpBoostDefinition.h"
#include "UtMcpItem.h"
#include "UtMcpBoostItem.generated.h"

UCLASS()
class UTMCPPROFILE_API UUtMcpBoostItem : public UUtMcpItem
{
	GENERATED_UCLASS_BODY()
	UFUNCTION(BlueprintCallable, Category = "Boost")
	UUtMcpBoostDefinition* GetInternalData() const;

	virtual void ParseAttributes(int64 ProfileRevision) override;

	const UUtMcpBoostDefinition* GetBoostDefinition() const { return GetItemDefinitionClass<const UUtMcpBoostDefinition>(); }
};
