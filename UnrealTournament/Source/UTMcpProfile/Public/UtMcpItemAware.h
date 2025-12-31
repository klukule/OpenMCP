// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpTypes.h"
#include "McpItemAware.h"
#include "UtMcpItemAware.generated.h"

UCLASS(BlueprintType, Abstract)
class UTMCPPROFILE_API UUtMcpItemAware : public UObject, public IMcpItemAware
{
	GENERATED_UCLASS_BODY()
	static FString TemplateType();
	static FString SuperTemplateType() { return TEXT("None"); }
	virtual FString GetTemplateType() const { return TemplateType(); };

	const FString GetTemplateId() const { return TemplateId; }

	virtual const UStruct* GetStaticClass() const { return UUtMcpItemAware::StaticClass(); }

	UFUNCTION(BlueprintPure, Category = "UT|Mcp")
	virtual int32 GetCount() const;

	virtual int32 GetStackSpace() const;

	UFUNCTION(BlueprintPure, Category = "UT|Mcp")
	const FString& GetMcpId() const;


	virtual bool IsValidMcpItem() const;

	UFUNCTION(BlueprintPure, Category = "UT|Mcp")
	virtual int32 GetLevel() const;


	const TSharedPtr<const FMcpItem> GetMcpItem() const { return McpItem; }

protected:
	//~ Begin UMcpItemAware Interface
	virtual bool PopulateFromMcpItem(const FMcpItem& McpItem) override;
	virtual void PostAdd() override {};
	virtual void ProcessItemDestroy() override;
	virtual bool ProcessAttributeChange(const FString& AttrName, const TSharedPtr<FJsonValue>& AttrValue, int64 ProfileRevision) override;
	virtual void UpdateQuantity(int32 Quantity) override;
	//~ End UMcpItemAware Interface

protected:
	UPROPERTY(BlueprintReadOnly)
	FString TemplateId;

	FString McpId;

	TSharedPtr<const FMcpItem> McpItem;
};
