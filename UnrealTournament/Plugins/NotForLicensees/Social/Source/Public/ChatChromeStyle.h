// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ChatChromeStyle.generated.h"

USTRUCT()
struct SOCIAL_API FChatChromeStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ChatBackgroundBrush;

	FChatChromeStyle& SetChatBackgroundBrush(const FSlateBrush& Value)
	{
		ChatBackgroundBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ChatEntryBackgroundBrush;

	FChatChromeStyle& SetChatEntryBackgroundBrush(const FSlateBrush& Value)
	{
		ChatEntryBackgroundBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ChannelBackgroundBrush;

	FChatChromeStyle& SetChannelBackgroundBrush(const FSlateBrush& Value)
	{
		ChannelBackgroundBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor ChatEntryBackgroundColor;

	FChatChromeStyle& SetChatEntryBackgroundColor(const FLinearColor& Value)
	{
		ChatEntryBackgroundColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush TabBackgroundBrush;

	FChatChromeStyle& SetTabBackgroundBrush(const FSlateBrush& Value)
	{
		TabBackgroundBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor NoneActiveTabColor;

	FChatChromeStyle& SetNoneActiveTabColor(const FLinearColor& Value)
	{
		NoneActiveTabColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor TabFontColor;

	FChatChromeStyle& SetTabFontColor(const FLinearColor& Value)
	{
		TabFontColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor TabFontColorInverted;

	FChatChromeStyle& SetTabFontColorInverted(const FLinearColor& Value)
	{
		TabFontColorInverted = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float TabWidth;

	FChatChromeStyle& SetTabWidth(const float& Value)
	{
		TabWidth = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin TabPadding;

	FChatChromeStyle& SetTabPadding(const FMargin& Value)
	{
		TabPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ChatWindowPadding;

	FChatChromeStyle& SetChatWindowPadding(const FMargin& Value)
	{
		ChatWindowPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ChatWindowToEntryMargin;

	FChatChromeStyle& SetChatWindowToEntryMargin(const FMargin& Value)
	{
		ChatWindowToEntryMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ChatChannelPadding;

	FChatChromeStyle& SetChatChannelPadding(const FMargin& Value)
	{
		ChatChannelPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ChatEntryPadding;

	FChatChromeStyle& SetChatEntryPadding(const FMargin& Value)
	{
		ChatEntryPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor ChatBackgroundColor;

	FChatChromeStyle& SetChatBackgroundColor(const FLinearColor& Value)
	{
		ChatBackgroundColor = Value;
		return *this;
	}
};
