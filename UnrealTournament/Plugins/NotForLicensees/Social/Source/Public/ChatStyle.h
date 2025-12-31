// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "ChatStyle.generated.h"

USTRUCT()
struct SOCIAL_API FChatStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FTextBlockStyle TextStyle;

	FChatStyle& SetTextStyle(const FTextBlockStyle& Value)
	{
		TextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FTextBlockStyle TimeStampTextStyle;

	FChatStyle& SetTimeStampTextStyle(const FTextBlockStyle& Value)
	{
		TimeStampTextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor TimeStampColor;

	FChatStyle& SetTimeStampColor(const FLinearColor& Value)
	{
		TimeStampColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor DefaultChatColor;

	FChatStyle& SetDefaultChatColor(const FLinearColor& Value)
	{
		DefaultChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor WhisperChatColor;

	FChatStyle& SetWhisperChatColor(const FLinearColor& Value)
	{
		WhisperChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor GlobalChatColor;

	FChatStyle& SetGlobalChatColor(const FLinearColor& Value)
	{
		GlobalChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor GameChatColor;

	FChatStyle& SetGameChatColor(const FLinearColor& Value)
	{
		GameChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor TeamChatColor;

	FChatStyle& SetTeamChatColor(const FLinearColor& Value)
	{
		TeamChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor PartyChatColor;

	FChatStyle& SetPartyChatColor(const FLinearColor& Value)
	{
		PartyChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor AdminChatColor;

	FChatStyle& SetAdminChatColor(const FLinearColor& Value)
	{
		AdminChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor GameAdminChatColor;

	FChatStyle& SetGameAdminChatColor(const FLinearColor& Value)
	{
		GameAdminChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor WhisperHyperlinkChatColor;

	FChatStyle& SetWhisperHyperlinkChatColor(const FLinearColor& Value)
	{
		WhisperHyperlinkChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor GlobalHyperlinkChatColor;

	FChatStyle& SetGlobalHyperlinkChatColor(const FLinearColor& Value)
	{
		GlobalHyperlinkChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor GameHyperlinkChatColor;

	FChatStyle& SetGameHyperlinkChatColor(const FLinearColor& Value)
	{
		GameHyperlinkChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor TeamHyperlinkChatColor;

	FChatStyle& SetTeamHyperlinkChatColor(const FLinearColor& Value)
	{
		TeamHyperlinkChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor PartyHyperlinkChatColor;

	FChatStyle& SetPartyHyperlinkChatColor(const FLinearColor& Value)
	{
		PartyHyperlinkChatColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor EnemyColor;

	FChatStyle& SetEnemyChatColor(const FLinearColor& Value)
	{
		EnemyColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FLinearColor FriendlyColor;

	FChatStyle& SetFriendlyChatColor(const FLinearColor& Value)
	{
		FriendlyColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FEditableTextBoxStyle ChatEntryTextStyle;

	FChatStyle& SetChatEntryTextStyle(const FEditableTextBoxStyle& Value)
	{
		ChatEntryTextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FEditableTextBoxStyle ChatDisplayTextStyle;

	FChatStyle& SetChatDisplayTextStyle(const FEditableTextBoxStyle& Value)
	{
		ChatDisplayTextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FScrollBoxStyle ScrollBorderStyle;

	FChatStyle& SetScrollBorderStyle(const FScrollBoxStyle& Value)
	{
		ScrollBorderStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush MessageNotificationBrush;

	FChatStyle& SetMessageNotificationBrush(const FSlateBrush& Value)
	{
		MessageNotificationBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ChatEntryPadding;

	FChatStyle& SetChatEntryPadding(const FMargin& Value)
	{
		ChatEntryPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float ChatEntryHeight;

	FChatStyle& SetChatEntryHeight(const float& Value)
	{
		ChatEntryHeight = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ChatMenuBackgroundBrush;

	FChatStyle& SetChatMenuBackground(const FSlateBrush& Value)
	{
		ChatMenuBackgroundBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendActionPadding;

	FChatStyle& SetFriendActionPadding(const FMargin& Value)
	{
		FriendActionPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendActionHeaderPadding;

	FChatStyle& SetFriendActionHeaderPadding(const FMargin& Value)
	{
		FriendActionHeaderPadding = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendActionStatusMargin;

	FChatStyle& SetFriendActionStatusPadding(const FMargin& Value)
	{
		FriendActionStatusMargin = Value;
		return *this;
	}
};
