// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsFontStyleService.h"
#include "ChatSettingsService.h"

class FFriendsFontStyleServiceImpl
	: public FFriendsFontStyleService
{
public:
	virtual void SetFontStyles(const FSocialFontStyle& InFriendsSmallFontStyle,
	                           const FSocialFontStyle& InFriendsNormalFontStyle,
	                           const FSocialFontStyle& InFriendsLargeFontStyle,
	                           const FSocialFontStyle& InChatFontStyle) override
	{
		FriendsSmallFontStyle = InFriendsSmallFontStyle;
		FriendsNormalFontStyle = InFriendsNormalFontStyle;
		FriendsLargeFontStyle = InFriendsLargeFontStyle;
		ChatFontStyle = InChatFontStyle;
	}

	virtual void SetUserFontSize(EChatFontType::Type InFontSize) override
	{
		FontSize = InFontSize;
	}

	virtual FSlateFontInfo GetSmallFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsSmallFontStyle.FontLarge;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsSmallFontStyle.FontSmall;
		}
		return FriendsSmallFontStyle.FontNormal;
	}

	virtual FSlateFontInfo GetSmallBoldFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsSmallFontStyle.FontLargeBold;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsSmallFontStyle.FontSmallBold;
		}
		return FriendsSmallFontStyle.FontNormalBold;
	}

	virtual FSlateFontInfo GetNormalFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsNormalFontStyle.FontLarge;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsNormalFontStyle.FontSmall;
		}
		return FriendsNormalFontStyle.FontNormal;
	}

	virtual FSlateFontInfo GetNormalBoldFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsNormalFontStyle.FontLargeBold;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsNormalFontStyle.FontSmallBold;
		}
		return FriendsNormalFontStyle.FontNormalBold;
	}

	virtual FSlateFontInfo GetLargeFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsLargeFontStyle.FontLarge;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsLargeFontStyle.FontSmall;
		}
		return FriendsLargeFontStyle.FontNormal;
	}

	virtual FSlateFontInfo GetLargeBoldFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return FriendsLargeFontStyle.FontLargeBold;
		}
		if (FontSize == EChatFontType::Small)
		{
			return FriendsLargeFontStyle.FontSmallBold;
		}
		return FriendsLargeFontStyle.FontNormalBold;
	}

	virtual FSlateFontInfo GetChatFont() const override
	{
		if (FontSize == EChatFontType::Large)
		{
			return ChatFontStyle.FontLargeBold;
		}
		if (FontSize == EChatFontType::Small)
		{
			return ChatFontStyle.FontSmallBold;
		}
		return ChatFontStyle.FontNormalBold;
	}

	virtual FString GetHyperlinkStyle(EChatMessageType::Type ChatType) const override
	{
		if (FontSize == EChatFontType::Large)
		{
			FString HyperlinkStyle = TEXT("UserNameTextStyle.DefaultHyperlinkLarge");
			switch (ChatType)
			{
			case EChatMessageType::Global:
				HyperlinkStyle = TEXT("UserNameTextStyle.GlobalHyperlinkLarge");
				break;
			case EChatMessageType::Whisper:
				HyperlinkStyle = TEXT("UserNameTextStyle.WhisperlinkLarge");
				break;
			case EChatMessageType::Party:
				HyperlinkStyle = TEXT("UserNameTextStyle.PartyHyperlinkLarge");
				break;
			case EChatMessageType::Game:
				HyperlinkStyle = TEXT("UserNameTextStyle.GameHyperlinkLarge");
				break;
			case EChatMessageType::Team:
				HyperlinkStyle = TEXT("UserNameTextStyle.TeamHyperlinkLarge");
				break;
			}
			return HyperlinkStyle;
		}
		if (FontSize == EChatFontType::Small)
		{
			FString HyperlinkStyle = TEXT("UserNameTextStyle.DefaultHyperlinkSmall");
			switch (ChatType)
			{
			case EChatMessageType::Global:
				HyperlinkStyle = TEXT("UserNameTextStyle.GlobalHyperlinkSmall");
				break;
			case EChatMessageType::Whisper:
				HyperlinkStyle = TEXT("UserNameTextStyle.WhisperlinkSmall");
				break;
			case EChatMessageType::Party:
				HyperlinkStyle = TEXT("UserNameTextStyle.PartyHyperlinkSmall");
				break;
			case EChatMessageType::Game:
				HyperlinkStyle = TEXT("UserNameTextStyle.GameHyperlinkSmall");
				break;
			case EChatMessageType::Team:
				HyperlinkStyle = TEXT("UserNameTextStyle.TeamHyperlinkSmall");
				break;
			}
			return HyperlinkStyle;
		}

		FString HyperlinkStyle = TEXT("UserNameTextStyle.DefaultHyperlink");
		switch (ChatType)
		{
		case EChatMessageType::Global:
			HyperlinkStyle = TEXT("UserNameTextStyle.GlobalHyperlink");
			break;
		case EChatMessageType::Whisper:
			HyperlinkStyle = TEXT("UserNameTextStyle.Whisperlink");
			break;
		case EChatMessageType::Party:
			HyperlinkStyle = TEXT("UserNameTextStyle.PartyHyperlink");
			break;
		case EChatMessageType::Game:
			HyperlinkStyle = TEXT("UserNameTextStyle.GameHyperlink");
			break;
		case EChatMessageType::Team:
			HyperlinkStyle = TEXT("UserNameTextStyle.TeamHyperlink");
			break;
		}
		return HyperlinkStyle;
	}

private:
	FFriendsFontStyleServiceImpl(const TSharedRef<class FChatSettingsService>& InSettingsService)
	{
		SettingsService = InSettingsService;
		FontSize = EChatFontType::Type(SettingsService->GetRadioOptionIndex(EChatSettingsType::FontSize));
	}

	void Initialize()
	{
		SettingsService->OnChatSettingRadioStateUpdated().AddSP(this, &FFriendsFontStyleServiceImpl::SettingUpdated);
	}

	void SettingUpdated(EChatSettingsType::Type Setting, uint8 InValue)
	{
		if (Setting == EChatSettingsType::FontSize)
		{
			FontSize = EChatFontType::Type(InValue);
			OnUserFontChanged().Broadcast();
		}
	}

	DECLARE_DERIVED_EVENT(FFriendsFontStyleServiceImpl, FFriendsFontStyleService::FUserFontChanged, FUserFontChanged)

	virtual FUserFontChanged& OnUserFontChanged() override
	{
		return UserFontChangedEvent;
	}

	FSocialFontStyle FriendsSmallFontStyle;
	FSocialFontStyle FriendsNormalFontStyle;
	FSocialFontStyle FriendsLargeFontStyle;
	FSocialFontStyle ChatFontStyle;
	EChatFontType::Type FontSize;
	TSharedPtr<FChatSettingsService> SettingsService;
	FUserFontChanged UserFontChangedEvent;

	friend FFriendsFontStyleServiceFactory;
};

TSharedRef<FFriendsFontStyleService> FFriendsFontStyleServiceFactory::Create(const TSharedRef<class FChatSettingsService>& SettingsService)
{
	TSharedRef<FFriendsFontStyleServiceImpl> StyleService(new FFriendsFontStyleServiceImpl(SettingsService));
	StyleService->Initialize();
	return StyleService;
}
