// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "McpItemDefinitionBase.generated.h"

UCLASS()
class MCPPROFILESYS_API UMcpItemDefinitionBase : public UDataAsset
{
	GENERATED_UCLASS_BODY()
public:
	virtual FString GetTemplateId() const PURE_VIRTUAL(UMcpItemDefinitionBase::GetTemplateId, return TEXT("INVALID"););

	virtual FText GetDisplayName() const;

public:
	virtual bool WriteJsonTemplate(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const;
	virtual bool WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const;

protected:
	virtual void PostLoad() override;

#if WITH_EDITOR
	virtual void PostEditChangeProperty(struct FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

#if WITH_EDITORONLY_DATA

private:
	UPROPERTY(Transient, VisibleAnywhere, Category = "Item", meta=(DisplayName = "Template ID / Persistent Name"))
	FString EditorTemplateId;
#endif
};
