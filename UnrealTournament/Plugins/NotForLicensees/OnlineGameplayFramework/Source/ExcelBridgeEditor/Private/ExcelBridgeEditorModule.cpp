// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "ExcelBridgeEditorPrivatePCH.h"
#include "ExcelBridgeEditorModule.h"
#include "ExcelBridge.h"
#include "ExcelImportUtilCustomization.h"

DEFINE_LOG_CATEGORY(LogExcelBridgeEditor);
IMPLEMENT_MODULE(FExcelBridgeEditorModule, ExcelBridgeEditor);

static const TCHAR* DllFilename = TEXT("Plugins/OnlineGameplayFramework/Dependencies/ExcelBridge.dll");

FExcelBridgeEditorModule::FExcelBridgeEditorModule()
	: DllHandle(nullptr)
	, NewExcelBridgeDllFunc(nullptr)
	, DeleteExcelBridgeDllFunc(nullptr) {}

FExcelBridgeEditorModule::~FExcelBridgeEditorModule()
{
	check(DllHandle == nullptr);
}

FExcelBridge* FExcelBridgeEditorModule::NewExcelBridge()
{
	if (DllHandle == nullptr)
	{
		FString FullPath = FPaths::GameDir() / DllFilename;
		DllHandle = FPlatformProcess::GetDllHandle(*FullPath);
		if (DllHandle == nullptr)
		{
			UE_LOG(LogExcelBridgeEditor, Error, TEXT("Unable to load DLL at %s"), *FullPath);
			return nullptr;
		}

		NewExcelBridgeDllFunc = (NewExcelBridgeSignature)FPlatformProcess::GetDllExport(DllHandle, TEXT("NewExcelBridge"));
		DeleteExcelBridgeDllFunc = (DeleteExcelBridgeSignature)FPlatformProcess::GetDllExport(DllHandle, TEXT("DeleteExcelBridge"));

		if (NewExcelBridgeDllFunc == nullptr || DeleteExcelBridgeDllFunc == nullptr)
		{
			UE_LOG(LogExcelBridgeEditor, Error, TEXT("Unable to map NewExcelBridge/DeleteExcelBridge from %s"), *FullPath);
			FPlatformProcess::FreeDllHandle(DllHandle);
			NewExcelBridgeDllFunc = nullptr;
			DeleteExcelBridgeDllFunc = nullptr;
			DllHandle = nullptr;
			return nullptr;
		}
	}

	check(NewExcelBridgeDllFunc);
	return NewExcelBridgeDllFunc();
}

void FExcelBridgeEditorModule::DeleteExcelBridge(FExcelBridge*& Bridge)
{
	if (Bridge == nullptr)
		return;
	check(DllHandle);
	check(DeleteExcelBridgeDllFunc);
	DeleteExcelBridgeDllFunc(Bridge);
	Bridge = nullptr;
}

bool FExcelBridgeEditorModule::Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	if (FParse::Command(&Cmd, TEXT("ExcelBridgeEditor")))
	{
		return false;
	}

	return false;
}

void FExcelBridgeEditorModule::StartupModule()
{
	FPropertyEditorModule& PropertyModule = FModuleManager::GetModuleChecked<FPropertyEditorModule>("PropertyEditor");
	PropertyModule.RegisterCustomPropertyTypeLayout("ExcelImportUtil", FOnGetPropertyTypeCustomizationInstance::CreateStatic(&FExcelImportUtilCustomization::MakeInstance));
	PropertyModule.NotifyCustomizationModuleChanged();
}

void FExcelBridgeEditorModule::ShutdownModule()
{
	if (DllHandle)
	{
		FPlatformProcess::FreeDllHandle(DllHandle);
		DllHandle = nullptr;
		NewExcelBridgeDllFunc = nullptr;
		DeleteExcelBridgeDllFunc = nullptr;
	}
}
