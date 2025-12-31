// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FInternationalizationArchive;
class UProperty;
class FJsonValue;

class GAMESUBCATALOGEDITOR_API FMultiLocHelper
{
public:
	FMultiLocHelper();

	DECLARE_DELEGATE_RetVal_TwoParams(TSharedPtr<FJsonValue>, CustomExportCallback, UProperty* /* Property */, const void* /* Value */);

	bool LoadAllArchives(const TCHAR* BypassCulture = TEXT("en-US"));
	bool LoadArchive(const FString& CultureCode, const FString& ArchivePath);
	bool LoadBypassCulture(const FString& CultureCode);
	FString GetLocalizedString(const FString& CultureCode, const FText& Text) const;
	inline const TArray<FString>& GetCultures() const { return Cultures; }
	inline const CustomExportCallback& GetTextExportCb() const { return TextExportCallback; }

private:
	CustomExportCallback TextExportCallback;
	TArray<FString> Cultures;
	TMap<FString, TSharedRef<FInternationalizationArchive>> Archives;
};
