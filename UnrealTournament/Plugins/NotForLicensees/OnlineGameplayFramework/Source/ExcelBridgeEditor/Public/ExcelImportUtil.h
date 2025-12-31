// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ExcelImportUtil.generated.h"

class FExcelBridge;

struct EXCELBRIDGEEDITOR_API FTableRecord
{
	FString TableName;
	TArray<FString> ColumnNames;
	TArray<TArray<FString>> Rows;

	TArray<int32> MapNamesToColumns(const TArray<FString>& Names, bool* bAllMappedSuccessfullyOut) const;
	TArray<const UProperty*> MapColumnsToProperties(const UStruct* Struct, bool* bAllMappedSuccessfullyOut) const;

	bool RowToProperties(int32 RowIdx, const TArray<const UProperty*>& PropertyMap, void* StructValueOut) const;
};

USTRUCT()
struct EXCELBRIDGEEDITOR_API FExcelImportUtil
{
	GENERATED_USTRUCT_BODY()

public:
	bool ImportFromXlsFile(const FString& FileName);
	bool Reimport();
	bool ImportFromRunningExcelInstance();
	FORCEINLINE const FString& GetLastFilePath() const { return LastExcelFilePath; }

public: 
	TArray<FString> RequiredTables;
	TArray<FString> OptionalTables;
	typedef TMap<FString, TSharedRef<FTableRecord>> TableMap;
	DECLARE_DELEGATE_RetVal_OneParam(bool, FOnImportTables, const TableMap&);
	FOnImportTables OnImportTables;
	FString LastErrorMessage;

private:
	bool ExportInternal(FExcelBridge* Bridge);

private:
	UPROPERTY()
	FString LastExcelFilePath;
};
