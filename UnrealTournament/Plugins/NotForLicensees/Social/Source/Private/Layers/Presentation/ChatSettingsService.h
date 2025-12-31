// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FChatSettingsService
	: public IChatSettingsService
	, public TSharedFromThis<FChatSettingsService>
{
public:
	virtual ~FChatSettingsService() {}
};

FACTORY(TSharedRef< FChatSettingsService >, FChatSettingsService);
