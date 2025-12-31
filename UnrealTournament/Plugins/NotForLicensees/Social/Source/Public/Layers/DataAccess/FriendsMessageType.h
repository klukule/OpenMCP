// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

namespace EChatMessageType
{
	enum Type : uint16
	{
		Custom = 0,
		Empty = 1 << 0,
		Whisper = 1 << 1,
		Global = 1 << 2,
		Party = 1 << 3,
		Game = 1 << 4,
		Admin = 1 << 5,
		Navigation = 1 << 6,
		LiveStreaming = 1 << 7,
		Team = 1 << 8,
		GameAdmin = 1 << 9,
		Combined = 1 << 10,
		Invalid = 1 << 11,
	};

	inline FString ToDebugString(EChatMessageType::Type Type)
	{
		static FString CustomString = TEXT("custom");
		static FString EmptyString = TEXT("empty");
		static FString WhisperString = TEXT("whisper");
		static FString GlobalString = TEXT("global");
		static FString PartyString = TEXT("party");
		static FString GameString = TEXT("game");
		static FString AdminString = TEXT("admin");
		static FString LiveStreamString = TEXT("twitch");
		static FString TeamString = TEXT("team");
		static FString InvalidString = TEXT("invalid");

		switch (Type)
		{
		case Custom: return CustomString;
		case Empty: return EmptyString;
		case Whisper: return WhisperString;
		case Global: return GlobalString;
		case Party: return PartyString;
		case Game: return GameString;
		case Admin: return AdminString;
		case LiveStreaming: return LiveStreamString;
		case Team: return TeamString;
		case Invalid: return InvalidString;

		default: return InvalidString;
		}
	}

	static FText EmptyShortcut = NSLOCTEXT("FriendsList", "EmptyShortcut", "/");
	static FText WhisperShortcut = NSLOCTEXT("FriendsList", "WhisperShortcut", "/whisper");
	static FText GlobalShortcut = NSLOCTEXT("FriendsList", "GlobalShortcut", "/global");
	static FText PartyShortcut = NSLOCTEXT("FriendsList", "PartyShortcut", "/party");
	static FText GameShortcut = NSLOCTEXT("FriendsList", "GameShortcut", "/game");
	static FText LiveStreamShortcut = NSLOCTEXT("FriendsList", "TwitchShortcut", "/twitch");
	static FText TeamShortcut = NSLOCTEXT("FriendsList", "TeamShortcut", "/team");

	inline FText ToText(EChatMessageType::Type Type)
	{
		static FText WhisperText = NSLOCTEXT("FriendsList", "Whisper", "WHISPER");
		static FText GlobalText = NSLOCTEXT("FriendsList", "Global", "GLOBAL");
		static FText PartyText = NSLOCTEXT("FriendsList", "Party", "PARTY");
		static FText AdminText = NSLOCTEXT("FriendsList", "Admin", "ADMIN");
		static FText LiveStreamText = NSLOCTEXT("FriendsList", "LiveStream", "TWITCH");
		static FText TeamText = NSLOCTEXT("FriendsList", "Team", "TEAM");

		switch (Type)
		{
		case Whisper: return WhisperText;
		case Global: return GlobalText;
		case Party: return PartyText;
		case Game: return PartyText;
		case Admin: return AdminText;
		case GameAdmin: return AdminText;
		case LiveStreaming: return LiveStreamText;
		case Team: return TeamText;

		default: return FText::GetEmpty();
		}
	}

	inline FString ShortcutString(EChatMessageType::Type Type)
	{
		switch (Type)
		{
		case Empty: return EmptyShortcut.ToString();
		case Whisper: return WhisperShortcut.ToString();
		case Global: return GlobalShortcut.ToString();
		case Party: return PartyShortcut.ToString();
		case Game: return GameShortcut.ToString();
		case LiveStreaming: return LiveStreamShortcut.ToString();
		case Team: return TeamShortcut.ToString();

		default: return FString();
		}
	}

	inline FText ShortcutParamString(EChatMessageType::Type Type)
	{
		static FText WhisperShortcutParam = NSLOCTEXT("FriendsList", "WhisperParam", "<player name> <message>");
		static FText GlobalShortcutParam = NSLOCTEXT("FriendsList", "GlobalParam", "<message>");
		static FText PartyShortcutParam = NSLOCTEXT("FriendsList", "PartyParam", "<message>");
		static FText GameShortcutParam = NSLOCTEXT("FriendsList", "GameParam", "<message>");
		static FText LiveStreamShortcutParam = NSLOCTEXT("FriendsList", "TwitterParam", "<message>");
		static FText TeamShortcutParam = NSLOCTEXT("FriendsList", "TeamParam", "<message>");

		switch (Type)
		{
		case Whisper: return WhisperShortcutParam;
		case Global: return GlobalShortcutParam;
		case Party: return PartyShortcutParam;
		case Game: return GameShortcutParam;
		case LiveStreaming: return LiveStreamShortcutParam;
		case Team: return TeamShortcutParam;

		default: return FText::GetEmpty();
		}
	}

	inline EChatMessageType::Type EnumFromString(FString ShortcutString)
	{
		if (ShortcutString == WhisperShortcut.ToString())
		{
			return EChatMessageType::Whisper;
		}
		else if (ShortcutString == GlobalShortcut.ToString())
		{
			return EChatMessageType::Global;
		}
		else if (ShortcutString == PartyShortcut.ToString())
		{
			return EChatMessageType::Party;
		}
		else if (ShortcutString == GameShortcut.ToString())
		{
			return EChatMessageType::Game;
		}
		else if (ShortcutString == LiveStreamShortcut.ToString())
		{
			return EChatMessageType::LiveStreaming;
		}
		else if (ShortcutString == TeamShortcut.ToString())
		{
			return EChatMessageType::Team;
		}
		else if (ShortcutString == EmptyShortcut.ToString())
		{
			return EChatMessageType::Empty;
		}
		return EChatMessageType::Invalid;
	}
};

namespace EChatActionType
{
	static FText ReplyText = NSLOCTEXT("FriendsList", "ReplyText", "/reply");
	static FText NavigateToWhisperText = NSLOCTEXT("FriendsList", "NavigateToWhisperTabText", "Navigate To Whisper Tab");
	static FText MuteText = NSLOCTEXT("FriendsList", "MuteTeamMember", "/mute");
	static FText UnMuteText = NSLOCTEXT("FriendsList", "UnMuteTeamMember", "/unmute");

	enum Type : uint8
	{
		Reply,
		NaviateToWhisper,
		Mute,
		UnMute,
		MuteAll,
		UnMuteAll,
		SelectingFriend,
		FriendSelected,
		Invalid,
	};

	inline FText ToText(EChatActionType::Type Type)
	{
		switch (Type)
		{
		case Reply: return ReplyText;
		case NaviateToWhisper: return NavigateToWhisperText;
		case Mute: return MuteText;
		case UnMute: return UnMuteText;

		default: return FText::GetEmpty();
		}
	}

	inline FString ShortcutString(EChatActionType::Type Type)
	{
		switch (Type)
		{
		case Reply: return ReplyText.ToString();
		case Mute: return MuteText.ToString();
		case UnMute: return UnMuteText.ToString();
		default: return FString();
		}
	}

	inline FText ShortcutParamString(EChatActionType::Type Type)
	{
		static FText ReplyParam = NSLOCTEXT("FriendsList", "ReplyParam", "- Reply to last whisper");
		static FText MuteParam = NSLOCTEXT("FriendsList", "MuteParam", "- Mute a team member");
		static FText UnMuteParam = NSLOCTEXT("FriendsList", "UnMuteParam", "- UnMute a team member");

		switch (Type)
		{
		case Reply: return ReplyParam;
		case Mute: return MuteParam;
		case UnMute: return UnMuteParam;

		default: return FText::GetEmpty();
		}
	}

	inline EChatActionType::Type EnumFromString(FString ShortcutString)
	{
		const FString ReplyShortcut = ReplyText.ToString();
		const FString NavigateToWhisperShortcut = NavigateToWhisperText.ToString();
		const FString MuteShortcut = MuteText.ToString();
		const FString UnMuteShortcut = UnMuteText.ToString();

		if (ShortcutString == ReplyShortcut)
		{
			return EChatActionType::Reply;
		}

		if (ShortcutString == NavigateToWhisperShortcut)
		{
			return EChatActionType::NaviateToWhisper;
		}

		if (ShortcutString == MuteShortcut)
		{
			return EChatActionType::Mute;
		}

		if (ShortcutString == UnMuteShortcut)
		{
			return EChatActionType::UnMute;
		}

		return EChatActionType::Invalid;
	}
};
