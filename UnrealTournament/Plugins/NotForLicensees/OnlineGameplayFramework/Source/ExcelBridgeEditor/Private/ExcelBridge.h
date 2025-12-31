// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FExcelBridge
{
public:
	struct Table
	{
		const wchar_t* Data;
		unsigned long long DataSize;
		int Width;
		int Height;
	};

	virtual bool OpenActiveWorkbook() = 0;
	virtual bool OpenWorkbook(const wchar_t* FileName) = 0;
	virtual Table GetTableList() = 0;
	virtual Table ExportTable(const wchar_t* TableName) = 0;
	virtual const wchar_t* GetError() = 0;

protected:
	FExcelBridge() {}
	~FExcelBridge() {}
};
