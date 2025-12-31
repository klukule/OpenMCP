// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "McpProfileSysPCH.h"

DEFINE_LOG_CATEGORY(LogProfileSys);

class FMcpProfileSysModule
	: public IModuleInterface
{
public:
	virtual void StartupModule() override {}
	virtual void ShutdownModule() override {}
};

IMPLEMENT_MODULE(FMcpProfileSysModule, McpProfileSys);
