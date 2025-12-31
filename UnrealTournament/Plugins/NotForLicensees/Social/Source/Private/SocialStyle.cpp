// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"

TSharedPtr<FSlateStyleSet> FSocialStyleModule::SocialModuleStyleInstance = NULL;

void FSocialStyleModule::Initialize(FSocialStyle SocialStyle)
{
	if (!SocialModuleStyleInstance.IsValid())
	{
		SocialModuleStyleInstance = Create(SocialStyle);
		FSlateStyleRegistry::RegisterSlateStyle(*SocialModuleStyleInstance);
	}
}

void FSocialStyleModule::Shutdown()
{
	if (SocialModuleStyleInstance.IsValid())
	{
		FSlateStyleRegistry::UnRegisterSlateStyle(*SocialModuleStyleInstance);
		ensure(SocialModuleStyleInstance.IsUnique());
		SocialModuleStyleInstance.Reset();
	}
}

FName FSocialStyleModule::GetStyleSetName()
{
	static FName StyleSetName(TEXT("Social"));
	return StyleSetName;
}

TSharedRef<FSlateStyleSet> FSocialStyleModule::Create(FSocialStyle SocialStyle)
{
	TSharedRef<FSlateStyleSet> Style = MakeShareable(new FSlateStyleSet("SocialStyle"));

	const FButtonStyle UserNameButton = FButtonStyle()
	                                    .SetNormal(FSlateNoResource())
	                                    .SetPressed(FSlateNoResource())
	                                    .SetHovered(FSlateNoResource());

	{
		const FTextBlockStyle DefaultTextSmall = FTextBlockStyle(SocialStyle.ChatStyle.TextStyle)
			.SetFont(SocialStyle.ChatFontStyle.FontSmallBold);

		const FTextBlockStyle GlobalChatFontSmall = FTextBlockStyle(DefaultTextSmall)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GlobalHyperlinkChatColor);

		const FTextBlockStyle GameChatFontSmall = FTextBlockStyle(DefaultTextSmall)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GameHyperlinkChatColor);

		const FTextBlockStyle TeamChatFontSmall = FTextBlockStyle(DefaultTextSmall)
			.SetColorAndOpacity(SocialStyle.ChatStyle.TeamHyperlinkChatColor);

		const FTextBlockStyle PartyChatFontSmall = FTextBlockStyle(DefaultTextSmall)
			.SetColorAndOpacity(SocialStyle.ChatStyle.PartyHyperlinkChatColor);

		const FTextBlockStyle WhisperChatFontSmall = FTextBlockStyle(DefaultTextSmall)
			.SetColorAndOpacity(SocialStyle.ChatStyle.WhisperHyperlinkChatColor);

		const FHyperlinkStyle GlobalChatHyperlinkSmall = FHyperlinkStyle()
		                                                 .SetUnderlineStyle(UserNameButton)
		                                                 .SetTextStyle(GlobalChatFontSmall)
		                                                 .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle GameChatHyperlinkSmall = FHyperlinkStyle()
		                                               .SetUnderlineStyle(UserNameButton)
		                                               .SetTextStyle(GameChatFontSmall)
		                                               .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle TeamChatHyperlinkSmall = FHyperlinkStyle()
		                                               .SetUnderlineStyle(UserNameButton)
		                                               .SetTextStyle(TeamChatFontSmall)
		                                               .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle PartyChatHyperlinkSmall = FHyperlinkStyle()
		                                                .SetUnderlineStyle(UserNameButton)
		                                                .SetTextStyle(PartyChatFontSmall)
		                                                .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle WhisperChatHyperlinkSmall = FHyperlinkStyle()
		                                                  .SetUnderlineStyle(UserNameButton)
		                                                  .SetTextStyle(WhisperChatFontSmall)
		                                                  .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle DefaultChatHyperlinkSmall = FHyperlinkStyle()
		                                                  .SetUnderlineStyle(UserNameButton)
		                                                  .SetTextStyle(DefaultTextSmall)
		                                                  .SetPadding(FMargin(0.0f));

		Style->Set("UserNameTextStyle.DefaultSmall", DefaultTextSmall);
		Style->Set("UserNameTextStyle.GlobalHyperlinkSmall", GlobalChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.GameHyperlinkSmall", GameChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.TeamHyperlinkSmall", TeamChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.PartyHyperlinkSmall", PartyChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.WhisperlinkSmall", WhisperChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.DefaultHyperlinkSmall", DefaultChatHyperlinkSmall);
		Style->Set("UserNameTextStyle.GlobalTextStyleSmall", GlobalChatFontSmall);
		Style->Set("UserNameTextStyle.GameTextStyleSmall", GameChatFontSmall);
		Style->Set("UserNameTextStyle.TeamTextStyleSmall", TeamChatFontSmall);
		Style->Set("UserNameTextStyle.PartyTextStyleSmall", PartyChatFontSmall);
		Style->Set("UserNameTextStyle.WhisperTextStyleSmall", WhisperChatFontSmall);

		Style->Set("MessageBreak", FTextBlockStyle(DefaultTextSmall)
		           .SetFont(FSlateFontInfo(
			           SocialStyle.NormalFontStyle.FontSmall.FontObject,
			           6,
			           SocialStyle.NormalFontStyle.FontSmall.TypefaceFontName
		           )));
	}


	{
		const FTextBlockStyle DefaultText = FTextBlockStyle(SocialStyle.ChatStyle.TextStyle)
			.SetFont(SocialStyle.ChatFontStyle.FontNormalBold);

		const FTextBlockStyle GlobalChatFont = FTextBlockStyle(DefaultText)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GlobalHyperlinkChatColor);

		const FTextBlockStyle GameChatFont = FTextBlockStyle(DefaultText)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GameHyperlinkChatColor);

		const FTextBlockStyle TeamChatFont = FTextBlockStyle(DefaultText)
			.SetColorAndOpacity(SocialStyle.ChatStyle.TeamHyperlinkChatColor);

		const FTextBlockStyle PartyChatFont = FTextBlockStyle(DefaultText)
			.SetColorAndOpacity(SocialStyle.ChatStyle.PartyHyperlinkChatColor);

		const FTextBlockStyle WhisperChatFont = FTextBlockStyle(DefaultText)
			.SetColorAndOpacity(SocialStyle.ChatStyle.WhisperHyperlinkChatColor);

		const FHyperlinkStyle GlobalChatHyperlink = FHyperlinkStyle()
		                                            .SetUnderlineStyle(UserNameButton)
		                                            .SetTextStyle(GlobalChatFont)
		                                            .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle GameChatHyperlink = FHyperlinkStyle()
		                                          .SetUnderlineStyle(UserNameButton)
		                                          .SetTextStyle(GameChatFont)
		                                          .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle TeamChatHyperlink = FHyperlinkStyle()
		                                          .SetUnderlineStyle(UserNameButton)
		                                          .SetTextStyle(TeamChatFont)
		                                          .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle PartyChatHyperlink = FHyperlinkStyle()
		                                           .SetUnderlineStyle(UserNameButton)
		                                           .SetTextStyle(PartyChatFont)
		                                           .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle WhisperChatHyperlink = FHyperlinkStyle()
		                                             .SetUnderlineStyle(UserNameButton)
		                                             .SetTextStyle(WhisperChatFont)
		                                             .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle DefaultChatHyperlink = FHyperlinkStyle()
		                                             .SetUnderlineStyle(UserNameButton)
		                                             .SetTextStyle(DefaultText)
		                                             .SetPadding(FMargin(0.0f));

		Style->Set("UserNameTextStyle.Default", DefaultText);
		Style->Set("UserNameTextStyle.GlobalHyperlink", GlobalChatHyperlink);
		Style->Set("UserNameTextStyle.GameHyperlink", GameChatHyperlink);
		Style->Set("UserNameTextStyle.TeamHyperlink", TeamChatHyperlink);
		Style->Set("UserNameTextStyle.PartyHyperlink", PartyChatHyperlink);
		Style->Set("UserNameTextStyle.Whisperlink", WhisperChatHyperlink);
		Style->Set("UserNameTextStyle.DefaultHyperlink", DefaultChatHyperlink);
		Style->Set("UserNameTextStyle.GlobalTextStyle", GlobalChatFont);
		Style->Set("UserNameTextStyle.GameTextStyle", GameChatFont);
		Style->Set("UserNameTextStyle.TeamTextStyle", TeamChatFont);
		Style->Set("UserNameTextStyle.PartyTextStyle", PartyChatFont);
		Style->Set("UserNameTextStyle.WhisperTextStyle", WhisperChatFont);
	}

	{
		const FTextBlockStyle DefaultTextLarge = FTextBlockStyle(SocialStyle.ChatStyle.TextStyle)
			.SetFont(SocialStyle.ChatFontStyle.FontLargeBold);

		const FTextBlockStyle GlobalChatFontLarge = FTextBlockStyle(DefaultTextLarge)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GlobalHyperlinkChatColor);

		const FTextBlockStyle GameChatFontLarge = FTextBlockStyle(DefaultTextLarge)
			.SetColorAndOpacity(SocialStyle.ChatStyle.GameHyperlinkChatColor);

		const FTextBlockStyle TeamChatFontLarge = FTextBlockStyle(DefaultTextLarge)
			.SetColorAndOpacity(SocialStyle.ChatStyle.TeamHyperlinkChatColor);

		const FTextBlockStyle PartyChatFontLarge = FTextBlockStyle(DefaultTextLarge)
			.SetColorAndOpacity(SocialStyle.ChatStyle.PartyHyperlinkChatColor);

		const FTextBlockStyle WhisperChatFontLarge = FTextBlockStyle(DefaultTextLarge)
			.SetColorAndOpacity(SocialStyle.ChatStyle.WhisperHyperlinkChatColor);

		const FHyperlinkStyle GlobalChatHyperlinkLarge = FHyperlinkStyle()
		                                                 .SetUnderlineStyle(UserNameButton)
		                                                 .SetTextStyle(GlobalChatFontLarge)
		                                                 .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle GameChatHyperlinkLarge = FHyperlinkStyle()
		                                               .SetUnderlineStyle(UserNameButton)
		                                               .SetTextStyle(GameChatFontLarge)
		                                               .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle TeamChatHyperlinkLarge = FHyperlinkStyle()
		                                               .SetUnderlineStyle(UserNameButton)
		                                               .SetTextStyle(TeamChatFontLarge)
		                                               .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle PartyChatHyperlinkLarge = FHyperlinkStyle()
		                                                .SetUnderlineStyle(UserNameButton)
		                                                .SetTextStyle(PartyChatFontLarge)
		                                                .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle WhisperChatHyperlinkLarge = FHyperlinkStyle()
		                                                  .SetUnderlineStyle(UserNameButton)
		                                                  .SetTextStyle(WhisperChatFontLarge)
		                                                  .SetPadding(FMargin(0.0f));

		const FHyperlinkStyle DefaultChatHyperlinkLarge = FHyperlinkStyle()
		                                                  .SetUnderlineStyle(UserNameButton)
		                                                  .SetTextStyle(DefaultTextLarge)
		                                                  .SetPadding(FMargin(0.0f));

		Style->Set("UserNameTextStyle.DefaultLarge", DefaultTextLarge);
		Style->Set("UserNameTextStyle.GlobalHyperlinkLarge", GlobalChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.GameHyperlinkLarge", GameChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.TeamHyperlinkLarge", TeamChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.PartyHyperlinkLarge", PartyChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.WhisperlinkLarge", WhisperChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.DefaultHyperlinkLarge", DefaultChatHyperlinkLarge);
		Style->Set("UserNameTextStyle.GlobalTextStyleLarge", GlobalChatFontLarge);
		Style->Set("UserNameTextStyle.GameTextStyleLarge", GameChatFontLarge);
		Style->Set("UserNameTextStyle.TeamTextStyleLarge", TeamChatFontLarge);
		Style->Set("UserNameTextStyle.PartyTextStyleLarge", PartyChatFontLarge);
		Style->Set("UserNameTextStyle.WhisperTextStyleLarge", WhisperChatFontLarge);
	}

	return Style;
}

void FSocialStyleModule::ReloadTextures()
{
	FSlateApplication::Get().GetRenderer()->ReloadTextureResources();
}

const ISlateStyle& FSocialStyleModule::Get()
{
	return *SocialModuleStyleInstance;
}
