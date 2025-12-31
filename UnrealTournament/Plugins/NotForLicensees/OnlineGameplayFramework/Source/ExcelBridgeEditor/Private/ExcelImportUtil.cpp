// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "ExcelBridgeEditorPrivatePCH.h"
#include "ExcelImportUtil.h"
#include "ExcelBridgeEditorModule.h"
#include "ExcelBridge.h"

TArray<int32> FTableRecord::MapNamesToColumns(const TArray<FString>& Names, bool* bAllMappedSuccessfullyOut) const
{
	TArray<int32> Out;
	Out.Reserve(Names.Num());
	bool bFoundAllNames = true;

	for (const FString& Name : Names)
	{
		int32 Index = -1;
		for (int32 i = 0; i < ColumnNames.Num(); ++i)
		{
			if (ColumnNames[i] == Name)
			{
				Index = i;
				break;
			}
		}
		Out.Push(Index);
	}

	if (bAllMappedSuccessfullyOut != nullptr)
	{
		*bAllMappedSuccessfullyOut = bFoundAllNames;
	}
	return Out;
}

TArray<const UProperty*> FTableRecord::MapColumnsToProperties(const UStruct* Struct, bool* bAllMappedSuccessfullyOut) const
{
	TArray<const UProperty*> Result;
	Result.Reserve(ColumnNames.Num());

	bool bFoundAllColumns = true;
	for (const FString& ColumnName : ColumnNames)
	{
		UProperty* Property = nullptr;
		for (TFieldIterator<UProperty> It(Struct); It; ++It)
		{
			UProperty* Prop = *It;
			if (Prop->GetName() == ColumnName)
			{
				Property = Prop;
				break;
			}
		}

		if (Property == nullptr)
		{
			bFoundAllColumns = false;
		}

		Result.Push(Property);
	}

	if (bAllMappedSuccessfullyOut != nullptr)
	{
		*bAllMappedSuccessfullyOut = bFoundAllColumns;
	}
	check(Result.Num() == ColumnNames.Num());
	return Result;
}


bool FTableRecord::RowToProperties(int32 RowIdx, const TArray<const UProperty*>& PropertyMap, void* StructValueOut) const
{
	check(PropertyMap.Num() == ColumnNames.Num());

	if (RowIdx < 0 || RowIdx >= Rows.Num())
	{
		UE_LOG(LogExcelBridgeEditor, Error, TEXT("RowIdx %d is out of bounds on %s"), RowIdx, *TableName);
		return false;
	}
	const TArray<FString>& Row = Rows[RowIdx];
	check(Row.Num() == ColumnNames.Num());

	bool bMappedAll = true;
	for (int i = 0, n = ColumnNames.Num(); i < n; ++i)
	{
		const UProperty* Property = PropertyMap[i];
		if (Property == nullptr)
		{
			continue;
		}

		const FString& CellValue = Row[i];
		void* Value = Property->ContainerPtrToValuePtr<uint8>(StructValueOut);
		if (Property->ImportText(*CellValue, Value, 0, nullptr, GWarn) == nullptr)
		{
			bMappedAll = false;
			UE_LOG(LogExcelBridgeEditor, Error, TEXT("%s failed to Import value of \"%s\""), *Property->GetName(), *CellValue);
			continue;
		}
	}
	return bMappedAll;
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define LOG_IMPORT_ERROR(...) \
	LastErrorMessage = FString::Printf(__VA_ARGS__); \
	UE_LOG(LogExcelBridgeEditor, Error, TEXT("%s"), *LastErrorMessage)


bool FExcelImportUtil::ImportFromXlsFile(const FString& FileName)
{
	FExcelBridgeEditorModule& Module = FExcelBridgeEditorModule::Get();
	FExcelBridge* Bridge = Module.NewExcelBridge();
	if (Bridge == nullptr)
	{
		return false;
	}

	FString FullPath = FPaths::ConvertRelativePathToFull(FileName);

	if (!Bridge->OpenWorkbook(*FullPath))
	{
		LOG_IMPORT_ERROR(TEXT("Unable to open workbook at \"%s\": %s"), *FullPath, Bridge->GetError());
		Module.DeleteExcelBridge(Bridge);
		return false;
	}

	if (!ExportInternal(Bridge))
	{
		Module.DeleteExcelBridge(Bridge);
		return false;
	}

	Module.DeleteExcelBridge(Bridge);
	LastExcelFilePath = FileName;
	return true;
}

bool FExcelImportUtil::Reimport()
{
	if (LastExcelFilePath.IsEmpty())
	{
		LOG_IMPORT_ERROR(TEXT("No previous import file found."));
		return false;
	}
	return ImportFromXlsFile(LastExcelFilePath);
}

bool FExcelImportUtil::ImportFromRunningExcelInstance()
{
	FExcelBridgeEditorModule& Module = FExcelBridgeEditorModule::Get();
	FExcelBridge* Bridge = Module.NewExcelBridge();
	if (Bridge == nullptr)
	{
		return false;
	}

	if (!Bridge->OpenActiveWorkbook())
	{
		LOG_IMPORT_ERROR(TEXT("Unable to find an active Excel instance with an open workbook.\n%s"), Bridge->GetError());
		Module.DeleteExcelBridge(Bridge);
		return false;
	}

	bool bSuccess = ExportInternal(Bridge);

	Module.DeleteExcelBridge(Bridge);
	return bSuccess;
}

static bool ReadString(FString& ValueOut, const wchar_t*& Ptr, const wchar_t* End)
{
	if (Ptr >= End)
	{
		return false;
	}
	const wchar_t* Start = Ptr;
	while (*Ptr != '\0')
	{
		++Ptr;
		if (Ptr >= End)
		{
			return false;
		}
	}
	ValueOut.AppendChars(Start, Ptr - Start);
	++Ptr;
	return true;
}

static TSharedPtr<FTableRecord> BuildTableRecord(const FString& TableName, const FExcelBridge::Table& Table, FString& LastErrorMessage)
{
	check(Table.Width > 0);
	check(Table.Height > 0);

	TSharedRef<FTableRecord> Record = MakeShareable(new FTableRecord());
	Record->TableName = TableName;
	Record->ColumnNames.SetNum(Table.Width);

	const wchar_t* Start = Table.Data;
	const wchar_t* End = Start + Table.DataSize;
	for (int i = 0; i < Table.Width; ++i)
	{
		if (!ReadString(Record->ColumnNames[i], Start, End))
		{
			LOG_IMPORT_ERROR(TEXT("Ran out of data strings while reading column name %d from table %s"), i, *TableName);
			return TSharedPtr<FTableRecord>();
		}
	}

	Record->Rows.SetNum(Table.Height - 1);
	for (int i = 0; i < Table.Height - 1; ++i)
	{
		TArray<FString>& Row = Record->Rows[i];
		Row.SetNum(Table.Width);
		for (int j = 0; j < Table.Width; ++j)
		{
			if (!ReadString(Row[j], Start, End))
			{
				LOG_IMPORT_ERROR(TEXT("Ran out of data strings while reading column %d from row %d of table %s"), j, i, *TableName);
				return TSharedPtr<FTableRecord>();
			}
		}
	}

	return Record;
}

bool FExcelImportUtil::ExportInternal(FExcelBridge* Bridge)
{
	check(Bridge);
	if (!OnImportTables.IsBound())
	{
		LOG_IMPORT_ERROR(TEXT("OnImportTables was not bound. Failing import."));
		return false;
	}

	TMap<FString, TSharedRef<FTableRecord>> Tables;

	for (const FString& TableName : RequiredTables)
	{
		FExcelBridge::Table Table = Bridge->ExportTable(*TableName);
		if (Table.Width <= 0 || Table.Height <= 0)
		{
			LOG_IMPORT_ERROR(TEXT("Failed to import required table %s"), *TableName);
			return false;
		}

		TSharedPtr<FTableRecord> TableRec = BuildTableRecord(TableName, Table, LastErrorMessage);
		if (!TableRec.IsValid())
		{
			LOG_IMPORT_ERROR(TEXT("Failed to parse required table %s"), *TableName);
			return false;
		}

		Tables.Add(TableName, TableRec.ToSharedRef());
	}

	for (const FString& TableName : OptionalTables)
	{
		FExcelBridge::Table Table = Bridge->ExportTable(*TableName);
		if (Table.Width <= 0 || Table.Height <= 0)
		{
			continue;
		}

		TSharedPtr<FTableRecord> TableRec = BuildTableRecord(TableName, Table, LastErrorMessage);
		if (!TableRec.IsValid())
		{
			LOG_IMPORT_ERROR(TEXT("Failed to parse optional table %s"), *TableName);
			return false;
		}

		Tables.Add(TableName, TableRec.ToSharedRef());
	}

	return OnImportTables.Execute(Tables);
}
