// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "McpProfileSysPCH.h"
#include "McpItemDefinitionBase.h"

UMcpItemDefinitionBase::UMcpItemDefinitionBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer) {}

FText UMcpItemDefinitionBase::GetDisplayName() const
{
	return FText::GetEmpty();
}

bool UMcpItemDefinitionBase::WriteJsonTemplate(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	bool bSuccess = true;
	Writer->WriteObjectStart();
	{
		Writer->WriteValue(TEXT("templateId"), GetTemplateId());
		Writer->WriteValue(TEXT("devName"), GetDisplayName().ToString());
		Writer->WriteObjectStart(TEXT("attributes"));
		if (!WriteJsonTemplateAttributes(Writer))
		{
			bSuccess = false;
		}
		Writer->WriteObjectEnd();
	}
	Writer->WriteObjectEnd();
	return bSuccess;
}

bool UMcpItemDefinitionBase::WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const
{
	return true;
}

void UMcpItemDefinitionBase::PostLoad()
{
	Super::PostLoad();
#if WITH_EDITORONLY_DATA
	EditorTemplateId = GetTemplateId();
#endif
}

#if WITH_EDITOR
void UMcpItemDefinitionBase::PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
#if WITH_EDITORONLY_DATA
	EditorTemplateId = GetTemplateId();
#endif
}
#endif
