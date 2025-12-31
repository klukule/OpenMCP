// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "UtMcpTypes.h"

#include "UtMcpProfileGroup.h"
#include "UtMcpProfileManager.h"

FUtSharedUrlContext FUtSharedUrlContext::Default;

FUtUrlContext::FUtUrlContext(const UUtMcpProfileBase& ForProfile, const FMcpQueryComplete& InCallback /*= FMcpQueryComplete()*/)
{
	if (ForProfile.IsSharedProfile())
		Context = new FUtSharedUrlContext(InCallback);
	else
		Context = new FClientUrlContext(InCallback);
}

FUtUrlContext::FUtUrlContext(const UUtMcpProfileManager& ForManager, const FMcpQueryComplete& InCallback /*= FMcpQueryComplete()*/)
{
	if (ForManager.IsSharedAccount())
		Context = new FUtSharedUrlContext(InCallback);
	else
		Context = new FClientUrlContext(InCallback);
}

FUtUrlContext::~FUtUrlContext()
{
	delete Context;
	Context = nullptr;
}
