// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once
#include "FriendsAndChatUserSettings.h"

class IChatSettingsService
{
public:
	virtual void LoadConfig() = 0;
	virtual void SaveConfig() = 0;
	virtual bool GetFlagOption(EChatSettingsType::Type Option) const = 0;
	virtual void SetFlagOption(EChatSettingsType::Type Option, bool CheckState) = 0;
	virtual bool GetRadioOption(EChatSettingsType::Type Option, uint8 Index) const = 0;
	virtual uint8 GetRadioOptionIndex(EChatSettingsType::Type Option) const = 0;
	virtual void SetRadioOption(EChatSettingsType::Type Option, uint8 Index) = 0;
	virtual float GetSliderValue(EChatSettingsType::Type OptionType) const = 0;
	virtual void SetSliderValue(EChatSettingsType::Type OptionType, float Value) = 0;
	virtual void SetBackButtons(TArray<FKey> BackKeys) = 0;
	virtual bool IsBackKey(FKey Key) const = 0;

	DECLARE_EVENT_TwoParams(IChatSettingsService, FChatSettingsStateUpdated, EChatSettingsType::Type, bool);
	virtual FChatSettingsStateUpdated& OnChatSettingStateUpdated() = 0;

	DECLARE_EVENT_TwoParams(IChatSettingsService, FChatSettingsRadioStateUpdated, EChatSettingsType::Type, uint8);
	virtual FChatSettingsRadioStateUpdated& OnChatSettingRadioStateUpdated() = 0;

	DECLARE_EVENT_TwoParams(IChatSettingsService, FChatSettingsValueUpdated, EChatSettingsType::Type, float);
	virtual FChatSettingsValueUpdated& OnChatSettingValueUpdated() = 0;
};
