// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpProfileGroup.h"

#include "UtMcpProfileGroup.generated.h"

USTRUCT()
struct FUtSharedUrlContext : public FBaseUrlContext
{
	GENERATED_USTRUCT_BODY()

public:
	static FUtSharedUrlContext Default;

	FUtSharedUrlContext(const FMcpQueryComplete& InCallback = FMcpQueryComplete())
		: FBaseUrlContext(InCallback, TEXT("McpSharedCommandUrl"), CXC_Client) {}
};

class UUtMcpProfileBase;
class UUtMcpProfileManager;

struct FUtUrlContext
{
	FUtUrlContext(const UUtMcpProfileBase& ForProfile, const FMcpQueryComplete& InCallback = FMcpQueryComplete());
	FUtUrlContext(const UUtMcpProfileManager& ForManager, const FMcpQueryComplete& InCallback = FMcpQueryComplete());
	~FUtUrlContext();

	FBaseUrlContext& GetContext() { return *Context; }

private:
	FBaseUrlContext* Context;
};
