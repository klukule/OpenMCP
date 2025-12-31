// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogEditorPCH.h"
#include "MultiLocHelper.h"
#include "Internationalization/InternationalizationArchive.h"
#include "Internationalization/Text.h"
#include "Serialization/JsonInternationalizationArchiveSerializer.h"

FMultiLocHelper::FMultiLocHelper()
{
	TextExportCallback.BindLambda([this](UProperty* Property, const void* Value)
	{
		TSharedPtr<FJsonValue> Result;

		UTextProperty* TextProperty = Cast<UTextProperty>(Property);
		if (TextProperty)
		{
			const FText& Text = *(const FText*)Value;

			TSharedPtr<FJsonObject> Out = MakeShareable(new FJsonObject());
			for (const FString& Culture : GetCultures())
			{
				FString LocalizedText = GetLocalizedString(Culture, Text);
				Out->SetStringField(Culture, LocalizedText);
			}

			Result = MakeShareable(new FJsonValueObject(Out));
		}

		return Result;
	});
}

bool FMultiLocHelper::LoadAllArchives(const TCHAR* BypassCulture)
{
	bool bSuccess = true;

	TArray<FString> LocalizationDirs;
	FString DirPath = FPaths::GameContentDir() / TEXT("Localization/Game/*");
	IFileManager::Get().FindFiles(LocalizationDirs, *DirPath, false, true);

	for (const FString& Culture : LocalizationDirs)
	{
		FString FilePath = FPaths::GameContentDir() / TEXT("Localization/Game") / *Culture / TEXT("Game.archive");
		FilePath = FPaths::ConvertRelativePathToFull(FilePath);

		if (FPaths::FileExists(FilePath))
		{
			if (!LoadArchive(Culture, FilePath))
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Unable to load archive for localization culture '%s'"), *Culture);
				bSuccess = false;
			}
		}
	}

	if (GetCultures().Num() <= 0)
	{
		if (BypassCulture != nullptr)
		{
			UE_LOG(LogGameSubCatalogEditor, Warning, TEXT("No localization directory found at %s. Assuming %s"), *DirPath, BypassCulture);
			if (!LoadBypassCulture(FString(BypassCulture)))
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Unable to load localization bypass culture '%s'"), BypassCulture);
				bSuccess = false;
			}
		}
		else
		{
			UE_LOG(LogGameSubCatalogEditor, Warning, TEXT("No localization directory found at %s"), *DirPath);
			bSuccess = false;
		}
	}

	return bSuccess;
}

bool FMultiLocHelper::LoadArchive(const FString& CultureCode, const FString& ArchivePath)
{
	FCulturePtr Culture = FInternationalization::Get().GetCulture(CultureCode);
	if (!Culture.IsValid())
	{
		return false;
	}

	FString FileContents;
	if (!FFileHelper::LoadFileToString(FileContents, *ArchivePath))
	{
		return false;
	}

	TSharedRef<FInternationalizationArchive> Archive = MakeShareable(new FInternationalizationArchive());
	if (!FJsonInternationalizationArchiveSerializer::DeserializeArchive(FileContents, Archive, nullptr, nullptr))
	{
		return false;
	}

	Cultures.AddUnique(CultureCode);
	Archives.Add(CultureCode, Archive);

	FString TwoLetterCode = Culture->GetTwoLetterISOLanguageName();
	if (!TwoLetterCode.Equals(CultureCode, ESearchCase::IgnoreCase))
	{
		if (!Archives.Contains(TwoLetterCode))
		{
			Cultures.AddUnique(TwoLetterCode);
			Archives.Add(TwoLetterCode, Archive);
		}
	}

	return true;
}

bool FMultiLocHelper::LoadBypassCulture(const FString& CultureCode)
{
	FCulturePtr Culture = FInternationalization::Get().GetCulture(CultureCode);
	if (!Culture.IsValid())
	{
		return false;
	}

	Cultures.AddUnique(CultureCode);

	FString TwoLetterCode = Culture->GetTwoLetterISOLanguageName();
	if (!TwoLetterCode.Equals(CultureCode, ESearchCase::IgnoreCase))
	{
		Cultures.AddUnique(TwoLetterCode);
	}

	return true;
}

FString FMultiLocHelper::GetLocalizedString(const FString& CultureCode, const FText& Text) const
{
	FString Namespace;
	FString Key;
	const FTextDisplayStringRef DisplayString = FTextInspector::GetSharedDisplayString(Text);
	const bool bFoundNamespaceAndKey = FTextLocalizationManager::Get().FindNamespaceAndKeyFromDisplayString(DisplayString, Namespace, Key);

	if (bFoundNamespaceAndKey)
	{
		const TSharedRef<FInternationalizationArchive>* ArchivePtr = Archives.Find(CultureCode);
		if (ArchivePtr)
		{
			const FInternationalizationArchive& Archive = *(*ArchivePtr);
			TSharedPtr<FArchiveEntry> Entry = Archive.FindEntryByKey(Namespace, Key, nullptr);
			if (Entry.IsValid())
			{
				const FString& FinalText = Entry->Translation.Text;
				if (!FinalText.IsEmpty())
				{
					return FinalText;
				}
			}
		}
	}

	const FString* Source = FTextInspector::GetSourceString(Text);
	if (Source)
	{
		return *Source;
	}

	return FString::Printf(TEXT("??%s/NoLocalization"), *CultureCode);
}
