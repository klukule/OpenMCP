// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ChatMarkupStyle.generated.h"

USTRUCT()
struct SOCIAL_API FChatMarkupStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle MarkupButtonStyle;

	FChatMarkupStyle& SetMarkupButtonStyle(const FButtonStyle& Value)
	{
		MarkupButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FTextBlockStyle MarkupTextStyle;

	FChatMarkupStyle& SetMarkupTextStyle(const FTextBlockStyle& Value)
	{
		MarkupTextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush MarkupBackground;

	FChatMarkupStyle& SetMarkupBackground(const FSlateBrush& Value)
	{
		MarkupBackground = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor ButtonColor;

	FChatMarkupStyle& SetButtonColor(const FSlateColor& Value)
	{
		ButtonColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor ButtonHoverColor;

	FChatMarkupStyle& SetButtonHoverColor(const FSlateColor& Value)
	{
		ButtonHoverColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor TipColor;

	FChatMarkupStyle& SetTipColor(const FSlateColor& Value)
	{
		TipColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SeperatorBrush;

	FChatMarkupStyle& SetSeperatorBrush(const FSlateBrush& Value)
	{
		SeperatorBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float SeperatorThickness;

	FChatMarkupStyle& SetSeperatorThickness(const float& Value)
	{
		SeperatorThickness = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin MarkupPadding;

	FChatMarkupStyle& SetMarkupPadding(const FMargin& Value)
	{
		MarkupPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ButtonPadding;

	FChatMarkupStyle& SetButtonPadding(const FMargin& Value)
	{
		ButtonPadding = Value;
		return *this;
	}
};
