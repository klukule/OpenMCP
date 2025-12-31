// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class ICustomSlashCommand
{
public:
	virtual void ExecuteCommand() = 0;
	virtual FString GetCommandToken() = 0;
	virtual bool IsEnabled() = 0;

	virtual ~ICustomSlashCommand() {};
};
