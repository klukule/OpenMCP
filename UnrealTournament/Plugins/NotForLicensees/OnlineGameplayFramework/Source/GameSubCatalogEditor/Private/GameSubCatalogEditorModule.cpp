// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogEditorPCH.h"

DEFINE_LOG_CATEGORY(LogGameSubCatalogEditor);

class FGameSubCatalogEditorModule
	: public IModuleInterface
{
public:
	virtual void StartupModule() override {}
	virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FGameSubCatalogEditorModule, GameSubCatalogEditor);
