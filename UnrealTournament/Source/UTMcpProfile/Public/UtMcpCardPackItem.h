// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpDefinition.h"
#include "UtMcpCardPackDefinition.h"
#include "McpProfile.h"
#include "UtMcpItem.h"
#include "UtMcpCardPackItem.generated.h"

UCLASS()
class UTMCPPROFILE_API UUtMcpCardPackItem : public UUtMcpItem
{
	GENERATED_UCLASS_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Card Pack")
	UUtMcpCardPackDefinition* GetInternalData() const;

	virtual void ParseAttributes(int64 ProfileRevision) override;

	const UUtMcpCardPackDefinition* GetCardPackDefinition() const { return GetItemDefinitionClass<const UUtMcpCardPackDefinition>(); }
};
