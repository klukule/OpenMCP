// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ModuleManager.h"

class FExcelBridge;

class FExcelBridgeEditorModule :
	public IModuleInterface, public FSelfRegisteringExec
{
public:
	FExcelBridgeEditorModule();
	~FExcelBridgeEditorModule();

	virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) override;

	static inline FExcelBridgeEditorModule& Get()
	{
		return FModuleManager::LoadModuleChecked<FExcelBridgeEditorModule>("ExcelBridgeEditor");
	}

	static inline bool IsAvailable()
	{
		return FModuleManager::Get().IsModuleLoaded("ExcelBridgeEditor");
	}

	FExcelBridge* NewExcelBridge();

	void DeleteExcelBridge(FExcelBridge*& Bridge);

private:

	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	void* DllHandle;

	typedef FExcelBridge* (*NewExcelBridgeSignature)();
	NewExcelBridgeSignature NewExcelBridgeDllFunc;

	typedef void (*DeleteExcelBridgeSignature)(FExcelBridge* Bridge);
	DeleteExcelBridgeSignature DeleteExcelBridgeDllFunc;
};
