// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FChatSettingsViewModel
	: public TSharedFromThis<FChatSettingsViewModel>
{
public:
	virtual ~FChatSettingsViewModel() {}

	virtual uint8 GetNumberOfStatesForSetting(EChatSettingsType::Type OptionType) const = 0;
	virtual FText GetNameOfStateForSetting(EChatSettingsType::Type OptionType, uint8 Index) const = 0;

	virtual void HandleCheckboxStateChanged(ECheckBoxState NewState, EChatSettingsType::Type OptionType) = 0;
	virtual ECheckBoxState GetOptionCheckState(EChatSettingsType::Type Option) const = 0;

	virtual void HandleRadioboxStateChanged(ECheckBoxState NewState, EChatSettingsType::Type OptionType, uint8 Index) = 0;
	virtual ECheckBoxState GetRadioOptionCheckState(EChatSettingsType::Type Option, uint8 Index) const = 0;

	virtual void HandleSliderValueChanged(float Value, EChatSettingsType::Type OptionType) = 0;
	virtual float GetSliderValue(EChatSettingsType::Type OptionType) const = 0;
};

FACTORY(TSharedRef< FChatSettingsViewModel >, FChatSettingsViewModel, const TSharedRef<IChatSettingsService>& ChatSettingsService);
