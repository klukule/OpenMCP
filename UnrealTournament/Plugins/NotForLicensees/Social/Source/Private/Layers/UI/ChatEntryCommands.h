// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#define LOCTEXT_NAMESPACE ""

class FChatEntryCommands
	: public TCommands<FChatEntryCommands>
{
public:
	FChatEntryCommands()
		: TCommands<FChatEntryCommands>(
			"ChatEntry",
			NSLOCTEXT("ChatEntryCommands", "Chat Commands", "Chat Commands"),
			NAME_None, FCoreStyle::Get().GetStyleSetName()
		) {}

public:

	virtual void RegisterCommands() override
	{
		UI_COMMAND(AutoFill, "Auto Fill", "Auto fill name", EUserInterfaceActionType::Button, FInputChord( EKeys::Tab ))
	}

public:
	TSharedPtr<FUICommandInfo> AutoFill;
};

#undef LOCTEXT_NAMESPACE
