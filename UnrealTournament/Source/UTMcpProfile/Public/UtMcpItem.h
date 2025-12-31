// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpItemAware.h"
#include "UtMcpDefinition.h"
#include "UtMcpItem.generated.h"

UCLASS(BlueprintType, Abstract)
class UTMCPPROFILE_API UUtMcpItem : public UUtMcpItemAware
{
	GENERATED_UCLASS_BODY()
	UFUNCTION(BlueprintPure, Category = "UT|Mcp|Trait")
	virtual int32 GetLevel() const override;

	UFUNCTION(BlueprintPure, Category = "UT|Mcp|Trait")
	virtual int32 GetCount() const override;

	virtual int32 GetStackSpace() const override;

	UPROPERTY(meta = (McpTemplateExport = "Exclude"))
	int32 Count;

	UPROPERTY(BlueprintReadOnly, Category = "UT|UI")
	int32 Level;

	virtual const UUtMcpDefinition* GetItemDefinition() const { return ItemDefinition; };

	template <typename T>
	FORCEINLINE const T* GetItemDefinitionClass() const
	{
		return Cast<const T>(GetItemDefinition());
	}

	virtual void ParseAttributes(int64 ProfileRevision);

protected:
	UPROPERTY()
	const UUtMcpDefinition* ItemDefinition;
};
