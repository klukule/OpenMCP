// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"
#include "UtMcpItemAware.h"
#include "JsonObjectConverter.h"

UUtMcpItemAware::UUtMcpItemAware(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

bool UUtMcpItemAware::PopulateFromMcpItem(const FMcpItem& McpItemIn)
{
	McpItem = McpItemIn.AsShared();
	McpId = McpItemIn.InstanceId;

	return FJsonObjectConverter::JsonAttributesToUStruct(McpItemIn.Attributes, GetStaticClass(), this, 0, 0);
}

void UUtMcpItemAware::ProcessItemDestroy()
{
	McpItem.Reset();
}

bool UUtMcpItemAware::ProcessAttributeChange(const FString& AttrName, const TSharedPtr<FJsonValue>& AttrValue, int64 ProfileRevision)
{
	return false;
}

void UUtMcpItemAware::UpdateQuantity(int32 Quantity)
{
	check(Quantity <= 1);
}

const FString& UUtMcpItemAware::GetMcpId() const
{
	return McpId;
}

FString UUtMcpItemAware::TemplateType()
{
	return TEXT("Definition");
}

bool UUtMcpItemAware::IsValidMcpItem() const
{
	return !McpId.IsEmpty();
}

int32 UUtMcpItemAware::GetCount() const
{
	return 1;
}

int32 UUtMcpItemAware::GetStackSpace() const
{
	return 0;
}

int32 UUtMcpItemAware::GetLevel() const
{
	return 1;
}
