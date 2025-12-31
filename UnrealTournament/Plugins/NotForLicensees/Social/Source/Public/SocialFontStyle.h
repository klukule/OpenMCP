// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "SocialFontStyle.generated.h"

USTRUCT()
struct SOCIAL_API FSocialFontStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontSmall;

	FSocialFontStyle& SetSmallFont(const FSlateFontInfo& Value)
	{
		FontSmall = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontSmallBold;

	FSocialFontStyle& SetSmallBoldFont(const FSlateFontInfo& Value)
	{
		FontSmallBold = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontNormal;

	FSocialFontStyle& SetNormalFont(const FSlateFontInfo& Value)
	{
		FontNormal = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontNormalBold;

	FSocialFontStyle& SetNormalBoldFont(const FSlateFontInfo& Value)
	{
		FontNormalBold = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontLarge;

	FSocialFontStyle& SetLargeFont(const FSlateFontInfo& Value)
	{
		FontLarge = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateFontInfo FontLargeBold;

	FSocialFontStyle& SetLargeBoldFont(const FSlateFontInfo& Value)
	{
		FontLargeBold = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor DefaultFontColor;

	FSocialFontStyle& SetDefaultFontColor(const FLinearColor& Value)
	{
		DefaultFontColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor InvertedFontColor;

	FSocialFontStyle& SetInvertedFontColor(const FLinearColor& Value)
	{
		InvertedFontColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor DefaultDullFontColor;

	FSocialFontStyle& SetDullFontColor(const FLinearColor& Value)
	{
		DefaultDullFontColor = Value;
		return *this;
	}
};
