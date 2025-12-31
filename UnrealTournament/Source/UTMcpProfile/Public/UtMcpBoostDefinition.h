// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "UtMcpDefinition.h"
#include "UtMcpBoostDefinition.generated.h"

UCLASS(BlueprintType, MinimalAPI)
class UUtMcpBoostDefinition : public UUtMcpDefinition
{
	GENERATED_UCLASS_BODY()
public:
	EUtBoostType GetBoostType() const
	{
		return BoostType;
	}

	int32 GetDurationOrCount() const
	{
		return DurationInHours;
	}

	virtual class UClass* GetItemInstanceClass() const override;

protected:
	virtual bool WriteJsonTemplateAttributes(const TSharedRef<class TJsonWriter<TCHAR, struct TPrettyJsonPrintPolicy<TCHAR>>>& Writer) const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	EUtBoostType BoostType;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (DisplayName = "HourDuration or WinCount"))
	int32 DurationInHours;
};
