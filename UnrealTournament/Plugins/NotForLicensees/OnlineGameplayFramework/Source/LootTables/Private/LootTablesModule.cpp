// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "LootTablesPCH.h"

DEFINE_LOG_CATEGORY(LogLootTables);

class FLootTablesModule
	: public IModuleInterface
{
public:
	virtual void StartupModule() override {}
	virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FLootTablesModule, LootTables);
