// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatSettingsService.h"
#include "FriendsAndChatUserSettings.h"

class FChatSettingsServiceImpl
	: public FChatSettingsService
{
public:

private:
	FChatSettingsServiceImpl()
	{
#if PLATFORM_PS4
		ChatSettings.FontSize = EChatFontType::Large;
#else
		ChatSettings.FontSize = EChatFontType::Small;
#endif
		ChatSettings.WindowHeight = EChatWindowHeight::Standard;
		ChatSettings.WindowOpacity = 0.5f;
		ChatSettings.bHideOffline = false;
		ChatSettings.bHideOutgoing = false;
		ChatSettings.bHideSuggestions = false;
		ChatSettings.bHideRecent = false;
		ChatSettings.bHideBlocked = true;
		ChatSettings.bShowNotifications = true;
		ChatSettings.bShowTimeStamps = true;
		ChatSettings.bFilterMatureLanguage = true;
		ChatSettings.bDisplayCharacterNames = true;
		LoadConfig();

		BackKeys.Add(EKeys::Gamepad_FaceButton_Right);
		BackKeys.Add(EKeys::Escape);
	}

	virtual void LoadConfig() override
	{
		struct Local
		{
			static bool GetBool(const TCHAR* Key, bool& Value)
			{
				if ((GConfig->GetBool(TEXT("ChatSettings"), Key, Value, GGameUserSettingsIni))
					|| (GConfig->GetBool(TEXT("ChatSettings"), Key, Value, GGameIni)))
				{
					return true;
				}
				return false;
			}

			static bool GetInt(const TCHAR* Key, int32& Value)
			{
				if ((GConfig->GetInt(TEXT("ChatSettings"), Key, Value, GGameUserSettingsIni))
					|| (GConfig->GetInt(TEXT("ChatSettings"), Key, Value, GGameIni)))
				{
					return true;
				}
				return false;
			}

			static bool GetFloat(const TCHAR* Key, float& Value)
			{
				if ((GConfig->GetFloat(TEXT("ChatSettings"), Key, Value, GGameUserSettingsIni))
					|| (GConfig->GetFloat(TEXT("ChatSettings"), Key, Value, GGameIni)))
				{
					return true;
				}
				return false;
			}
		};

		Local::GetBool(TEXT("ShowNotifications"), ChatSettings.bShowNotifications);
		Local::GetBool(TEXT("NeverFadeMessages"), ChatSettings.bNeverFadeMessages);
		Local::GetBool(TEXT("ShowTimeStamps"), ChatSettings.bShowTimeStamps);
		Local::GetBool(TEXT("ShowWhispersInAllTabs"), ChatSettings.bShowWhispersInAllTabs);
		Local::GetBool(TEXT("ShowCustomTab"), ChatSettings.bShowCustomTab);
		Local::GetBool(TEXT("ShowWhispersTab"), ChatSettings.bShowWhispersTab);
		Local::GetBool(TEXT("ShowCombatAndEventsTab"), ChatSettings.bShowCombatAndEventsTab);
		Local::GetBool(TEXT("ShowClanTabs"), ChatSettings.bShowClanTabs);
		Local::GetBool(TEXT("HideOffline"), ChatSettings.bHideOffline);
		Local::GetBool(TEXT("HideOutgoing"), ChatSettings.bHideOutgoing);
		Local::GetBool(TEXT("HideSuggestions"), ChatSettings.bHideSuggestions);
		Local::GetBool(TEXT("HideRecent"), ChatSettings.bHideRecent);
		Local::GetBool(TEXT("HideBlocked"), ChatSettings.bHideBlocked);
		Local::GetBool(TEXT("FilterMatureLanguage"), ChatSettings.bFilterMatureLanguage);
		Local::GetBool(TEXT("DisplayCharacterNames"), ChatSettings.bDisplayCharacterNames);

		int32 FontSize = ChatSettings.FontSize;
		Local::GetInt(TEXT("FontSize"), FontSize);
		ChatSettings.FontSize = EChatFontType::Type(FontSize);

		int32 WindowHeight = ChatSettings.WindowHeight;
		Local::GetInt(TEXT("WindowHeight"), WindowHeight);
		ChatSettings.WindowHeight = EChatWindowHeight::Type(WindowHeight);

		Local::GetFloat(TEXT("WindowOpacity"), ChatSettings.WindowOpacity);
	}

	virtual void SaveConfig() override
	{
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowNotifications"), ChatSettings.bShowNotifications, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("NeverFadeMessages"), ChatSettings.bNeverFadeMessages, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowTimeStamps"), ChatSettings.bShowTimeStamps, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowWhispersInAllTabs"), ChatSettings.bShowWhispersInAllTabs, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowCustomTab"), ChatSettings.bShowCustomTab, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowWhispersTab"), ChatSettings.bShowWhispersTab, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowCombatAndEventsTab"), ChatSettings.bShowCombatAndEventsTab, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("ShowClanTabs"), ChatSettings.bShowClanTabs, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("HideOffline"), ChatSettings.bHideOffline, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("HideOutgoing"), ChatSettings.bHideOutgoing, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("HideSuggestions"), ChatSettings.bHideSuggestions, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("HideRecent"), ChatSettings.bHideRecent, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("HideBlocked"), ChatSettings.bHideBlocked, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("FilterMatureLanguage"), ChatSettings.bFilterMatureLanguage, GGameUserSettingsIni);
		GConfig->SetBool(TEXT("ChatSettings"), TEXT("DisplayCharacterNames"), ChatSettings.bDisplayCharacterNames, GGameUserSettingsIni);

		GConfig->SetInt(TEXT("ChatSettings"), TEXT("FontSize"), ChatSettings.FontSize, GGameUserSettingsIni);
		GConfig->SetInt(TEXT("ChatSettings"), TEXT("WindowHeight"), ChatSettings.WindowHeight, GGameUserSettingsIni);

		GConfig->SetFloat(TEXT("ChatSettings"), TEXT("WindowOpacity"), ChatSettings.WindowOpacity, GGameUserSettingsIni);
	}

	virtual bool GetFlagOption(EChatSettingsType::Type Option) const override
	{
		check(EChatSettingsOptionType::GetOptionType(Option) == EChatSettingsOptionType::CheckBox);
		switch (Option)
		{
		case EChatSettingsType::ShowNotifications:
			{
				return ChatSettings.bShowNotifications;
				break;
			}
		case EChatSettingsType::NeverFadeMessages:
			{
				return ChatSettings.bNeverFadeMessages;
				break;
			}
		case EChatSettingsType::ShowTimeStamps:
			{
				return ChatSettings.bShowTimeStamps;
				break;
			}
		case EChatSettingsType::ShowWhispersInAllTabs:
			{
				return ChatSettings.bShowWhispersInAllTabs;
				break;
			}
		case EChatSettingsType::ShowCustomTab:
			{
				return ChatSettings.bShowCustomTab;
				break;
			}
		case EChatSettingsType::ShowWhispersTab:
			{
				return ChatSettings.bShowWhispersTab;
				break;
			}
		case EChatSettingsType::ShowCombatAndEventsTab:
			{
				return ChatSettings.bShowCombatAndEventsTab;
				break;
			}
		case EChatSettingsType::ShowClanTabs:
			{
				return ChatSettings.bShowClanTabs;
				break;
			}
		case EChatSettingsType::HideOffline:
			{
				return ChatSettings.bHideOffline;
				break;
			}
		case EChatSettingsType::HideOutgoing:
			{
				return ChatSettings.bHideOutgoing;
				break;
			}
		case EChatSettingsType::HideSuggestions:
			{
				return ChatSettings.bHideSuggestions;
				break;
			}
		case EChatSettingsType::HideRecent:
			{
				return ChatSettings.bHideRecent;
				break;
			}
		case EChatSettingsType::HideBlocked:
			{
				return ChatSettings.bHideBlocked;
				break;
			}
		case EChatSettingsType::FilterMatureLanguage:
			{
				return ChatSettings.bFilterMatureLanguage;
				break;
			}

		case EChatSettingsType::DisplayCharacterNames:
			{
				return ChatSettings.bDisplayCharacterNames;
				break;
			}

		default:
			return false;
		};
	}

	virtual void SetFlagOption(EChatSettingsType::Type Option, bool CheckState) override
	{
		check(EChatSettingsOptionType::GetOptionType(Option) == EChatSettingsOptionType::CheckBox);
		switch (Option)
		{
		case EChatSettingsType::ShowNotifications:
			{
				ChatSettings.bShowNotifications = CheckState;
				break;
			}
		case EChatSettingsType::NeverFadeMessages:
			{
				ChatSettings.bNeverFadeMessages = CheckState;
				break;
			}
		case EChatSettingsType::ShowTimeStamps:
			{
				ChatSettings.bShowTimeStamps = CheckState;
				break;
			}
		case EChatSettingsType::ShowWhispersInAllTabs:
			{
				ChatSettings.bShowWhispersInAllTabs = CheckState;
				break;
			}
		case EChatSettingsType::ShowCustomTab:
			{
				ChatSettings.bShowCustomTab = CheckState;
				break;
			}
		case EChatSettingsType::ShowWhispersTab:
			{
				ChatSettings.bShowWhispersTab = CheckState;
				break;
			}
		case EChatSettingsType::ShowCombatAndEventsTab:
			{
				ChatSettings.bShowCombatAndEventsTab = CheckState;
				break;
			}
		case EChatSettingsType::ShowClanTabs:
			{
				ChatSettings.bShowClanTabs = CheckState;
				break;
			}
		case EChatSettingsType::HideOffline:
			{
				ChatSettings.bHideOffline = CheckState;
				break;
			}
		case EChatSettingsType::HideOutgoing:
			{
				ChatSettings.bHideOutgoing = CheckState;
				break;
			}
		case EChatSettingsType::HideSuggestions:
			{
				ChatSettings.bHideSuggestions = CheckState;
				break;
			}
		case EChatSettingsType::HideRecent:
			{
				ChatSettings.bHideRecent = CheckState;
				break;
			}
		case EChatSettingsType::HideBlocked:
			{
				ChatSettings.bHideBlocked = CheckState;
				break;
			}
		case EChatSettingsType::FilterMatureLanguage:
			{
				ChatSettings.bFilterMatureLanguage = CheckState;
				break;
			}
		case EChatSettingsType::DisplayCharacterNames:
			{
				ChatSettings.bDisplayCharacterNames = CheckState;
				break;
			}
		};
		OnChatSettingStateUpdated().Broadcast(Option, CheckState);
		SaveConfig();
	}

	virtual bool GetRadioOption(EChatSettingsType::Type Option, uint8 Index) const override
	{
		check(EChatSettingsOptionType::GetOptionType(Option) == EChatSettingsOptionType::RadioBox);
		switch (Option)
		{
		case EChatSettingsType::FontSize:
			{
				return ChatSettings.FontSize == EChatFontType::Type(Index);
				break;
			}
		case EChatSettingsType::WindowHeight:
			{
				return ChatSettings.WindowHeight == EChatWindowHeight::Type(Index);
				break;
			}
		default:
			return false;
		}
	}

	virtual uint8 GetRadioOptionIndex(EChatSettingsType::Type Option) const override
	{
		check(EChatSettingsOptionType::GetOptionType(Option) == EChatSettingsOptionType::RadioBox);
		switch (Option)
		{
		case EChatSettingsType::FontSize:
			{
				return ChatSettings.FontSize;
				break;
			}
		case EChatSettingsType::WindowHeight:
			{
				return ChatSettings.WindowHeight;
				break;
			}
		default:
			return 0;
		}
	}

	virtual void SetRadioOption(EChatSettingsType::Type Option, uint8 Index) override
	{
		check(EChatSettingsOptionType::GetOptionType(Option) == EChatSettingsOptionType::RadioBox);
		switch (Option)
		{
		case EChatSettingsType::FontSize:
			{
				ChatSettings.FontSize = EChatFontType::Type(Index);
				break;
			}
		case EChatSettingsType::WindowHeight:
			{
				ChatSettings.WindowHeight = EChatWindowHeight::Type(Index);

				break;
			}
		};
		OnChatSettingRadioStateUpdated().Broadcast(Option, Index);
		SaveConfig();
	}

	virtual float GetSliderValue(EChatSettingsType::Type OptionType) const override
	{
		check(EChatSettingsOptionType::GetOptionType(OptionType) == EChatSettingsOptionType::Slider);
		if (OptionType == EChatSettingsType::WindowOpacity)
		{
			return ChatSettings.WindowOpacity;
		}
		return 0;
	}

	virtual void SetSliderValue(EChatSettingsType::Type OptionType, float Value) override
	{
		check(EChatSettingsOptionType::GetOptionType(OptionType) == EChatSettingsOptionType::Slider);
		if (OptionType == EChatSettingsType::WindowOpacity)
		{
			ChatSettings.WindowOpacity = Value;
		}
		OnChatSettingValueUpdated().Broadcast(OptionType, Value);
		SaveConfig();
	}

	virtual void SetBackButtons(TArray<FKey> InBackKeys) override
	{
		BackKeys = InBackKeys;
	}

	virtual bool IsBackKey(FKey Key) const override
	{
		return BackKeys.Contains(Key);
	}

	DECLARE_DERIVED_EVENT(FChatSettingsServiceImpl, IChatSettingsService::FChatSettingsStateUpdated, FChatSettingsStateUpdated);

	virtual FChatSettingsStateUpdated& OnChatSettingStateUpdated() override
	{
		return ChatSettingsStateUpdatedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatSettingsServiceImpl, IChatSettingsService::FChatSettingsRadioStateUpdated, FChatSettingsRadioStateUpdated);

	virtual FChatSettingsRadioStateUpdated& OnChatSettingRadioStateUpdated() override
	{
		return ChatSettingsRadioStateUpdatedEvent;
	}

	DECLARE_DERIVED_EVENT(FChatSettingsServiceImpl, IChatSettingsService::FChatSettingsValueUpdated, FChatSettingsValueUpdated);

	virtual FChatSettingsValueUpdated& OnChatSettingValueUpdated() override
	{
		return ChatSettingsValueUpdatedEvent;
	}

private:
	FFriendsAndChatSettings ChatSettings;
	FChatSettingsStateUpdated ChatSettingsStateUpdatedEvent;
	FChatSettingsRadioStateUpdated ChatSettingsRadioStateUpdatedEvent;
	FChatSettingsValueUpdated ChatSettingsValueUpdatedEvent;
	TArray<FKey> BackKeys;

	friend FChatSettingsServiceFactory;
};

TSharedRef<FChatSettingsService> FChatSettingsServiceFactory::Create()
{
	TSharedRef<FChatSettingsServiceImpl> ChatSettingsService(new FChatSettingsServiceImpl());
	return ChatSettingsService;
}
