// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "SocialFontStyle.h"
#include "ChatChromeStyle.h"
#include "ChatMarkupStyle.h"
#include "ChatStyle.h"
#include "SocialListStyle.h"

#include "SocialStyle.generated.h"

USTRUCT()
struct SOCIAL_API FSocialStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FScrollBarStyle ScrollBarStyle;

	FSocialStyle& SetScrollBarStyle(const FScrollBarStyle& Value)
	{
		ScrollBarStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle ActionButtonStyle;

	FSocialStyle& SetActionButtonStyle(const FButtonStyle& Value)
	{
		ActionButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSocialFontStyle SmallFontStyle;

	FSocialStyle& SetSmallFontStyle(const FSocialFontStyle& Value)
	{
		SmallFontStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSocialFontStyle NormalFontStyle;

	FSocialStyle& SetNormalFontStyle(const FSocialFontStyle& Value)
	{
		NormalFontStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSocialFontStyle LargeFontStyle;

	FSocialStyle& SetLargeFontStyle(const FSocialFontStyle& Value)
	{
		LargeFontStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSocialFontStyle ChatFontStyle;

	FSocialStyle& SetChatFontStyle(const FSocialFontStyle& Value)
	{
		ChatFontStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FCheckBoxStyle CheckBoxStyle;

	FSocialStyle& SetCheckBoxStyle(const FCheckBoxStyle& Value)
	{
		CheckBoxStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FCheckBoxStyle RadioBoxStyle;

	FSocialStyle& SetRadioBoxStyle(const FCheckBoxStyle& Value)
	{
		RadioBoxStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSocialListStyle SocialListStyle;

	FSocialStyle& SetSocialListStyle(const FSocialListStyle& Value)
	{
		SocialListStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FChatStyle ChatStyle;

	FSocialStyle& SetChatStyle(const FChatStyle& Value)
	{
		ChatStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FChatChromeStyle ChatChromeStyle;

	FSocialStyle& SetChatChromeStyle(const FChatChromeStyle& Value)
	{
		ChatChromeStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FChatMarkupStyle ChatMarkupStyle;

	FSocialStyle& SetChatMarkupStyle(const FChatMarkupStyle& Value)
	{
		ChatMarkupStyle = Value;
		return *this;
	}
};

class FSocialStyleModule
{
public:
	static void Initialize(FSocialStyle FriendStyle);

	static void Shutdown();

	static void ReloadTextures();

	static const ISlateStyle& Get();

	static FName GetStyleSetName();

private:
	static TSharedRef<class FSlateStyleSet> Create(FSocialStyle FriendStyle);

private:
	static TSharedPtr<class FSlateStyleSet> SocialModuleStyleInstance;
};
