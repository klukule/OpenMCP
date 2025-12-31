// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogPCH.h"

DEFINE_LOG_CATEGORY(LogGameSubCatalog);

class FGameSubCatalogModule
	: public IModuleInterface
{
public:

	virtual void StartupModule() override {}
	virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FGameSubCatalogModule, GameSubCatalog);
