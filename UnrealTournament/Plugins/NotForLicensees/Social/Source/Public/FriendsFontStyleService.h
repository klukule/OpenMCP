// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SOCIAL_API FFriendsFontStyleService
	: public TSharedFromThis<FFriendsFontStyleService>
{
public:
	virtual ~FFriendsFontStyleService() {}

	virtual void SetFontStyles(const FSocialFontStyle& FriendsSmallFontStyle,
	                           const FSocialFontStyle& FriendsNormalFontStyle,
	                           const FSocialFontStyle& FriendsLargeFontStyle,
	                           const FSocialFontStyle& ChatFontStyle) = 0;

	virtual void SetUserFontSize(EChatFontType::Type FontSize) = 0;

	virtual FSlateFontInfo GetSmallFont() const = 0;
	virtual FSlateFontInfo GetSmallBoldFont() const = 0;

	virtual FSlateFontInfo GetNormalFont() const = 0;
	virtual FSlateFontInfo GetNormalBoldFont() const = 0;

	virtual FSlateFontInfo GetLargeFont() const = 0;
	virtual FSlateFontInfo GetLargeBoldFont() const = 0;

	virtual FSlateFontInfo GetChatFont() const = 0;
	virtual FString GetHyperlinkStyle(EChatMessageType::Type ChatType) const = 0;

	DECLARE_EVENT(FFriendsFontStyleService, FUserFontChanged)

	virtual FUserFontChanged& OnUserFontChanged() = 0;
};

FACTORY(TSharedRef< FFriendsFontStyleService >, FFriendsFontStyleService, const TSharedRef<class FChatSettingsService>& SettingsService);
