// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

namespace EMessageType
{
	enum Type
	{
		ChatMessage,
		PresenceChange,
		JoinGame,
		GameInvite,
		FriendInviteSent,
		FriendInvite,
		FriendAccepted,
		MessageHandled,
		ClanInvite,
	};
};

namespace EResponseType
{
	enum Type
	{
		Response_Accept,
		Response_Reject,
		Response_Ignore,
	};
};

class FUniqueNetId;

namespace EFriendsDisplayLists
{
	enum Type
	{
		SuggestedFriendsDisplay,
		GameInviteDisplay,
		FriendRequestsDisplay,
		DefaultDisplay,
		OutgoingFriendInvitesDisplay,
		RecentPlayersDisplay,
		BlockedPlayersDisplay,
		ClanMemberDisplay,
		PartyMember,
		TeamMember,
		MAX_None
	};

	inline const FText ToFText(EFriendsDisplayLists::Type EnumVal)
	{
		static const FText FriendsList = NSLOCTEXT("FriendsListTypes", "FriendsList", "ONLINE");
		static const FText RecentPlayersList = NSLOCTEXT("FriendsListTypes", "RecentPlayersList", "RECENT PLAYERS");
		static const FText BlockedPlayersList = NSLOCTEXT("FriendsListTypes", "BlockedPlayersList", "BLOCKED PLAYERS");
		static const FText FriendRequestList = NSLOCTEXT("FriendsListTypes", "InvitesList", "FRIEND REQUESTS");
		static const FText OutgoingFriendRequestList = NSLOCTEXT("FriendsListTypes", "OutgoingInvites", "OUTGOING");
		static const FText GameInviteList = NSLOCTEXT("FriendsListTypes", "GameInvites", "INVITATIONS");
		static const FText ClanMemberList = NSLOCTEXT("FriendsListTypes", "ClanMember", "MEMBERS");
		static const FText SuggestedList = NSLOCTEXT("FriendsListTypes", "SuggestedList", "SUGGESTIONS");

		switch (EnumVal)
		{
		case DefaultDisplay: return FriendsList;
		case RecentPlayersDisplay: return RecentPlayersList;
		case BlockedPlayersDisplay: return BlockedPlayersList;
		case FriendRequestsDisplay: return FriendRequestList;
		case OutgoingFriendInvitesDisplay: return OutgoingFriendRequestList;
		case GameInviteDisplay: return GameInviteList;
		case ClanMemberDisplay: return ClanMemberList;
		case SuggestedFriendsDisplay: return SuggestedList;
		}

		return FText::GetEmpty();
	}
};


class FFriendsAndChatMessage
{
public:
	FFriendsAndChatMessage(const FString& InMessage)
		: MessageConent(InMessage)
		, bAutoAccept(false) {}

	FFriendsAndChatMessage(const FString& InMessage, const TSharedRef<const FUniqueNetId> InUniqueFriendID)
		: MessageConent(InMessage)
		, UniqueFriendID(InUniqueFriendID)
		, bAutoAccept(false) {}

	FString GetMessage()
	{
		return MessageConent;
	}

	const TSharedRef<const FUniqueNetId> GetUniqueID()
	{
		return UniqueFriendID.ToSharedRef();
	}

	bool HasValidUniqueID()
	{
		return UniqueFriendID.IsValid();
	}

	const TSharedRef<const FUniqueNetId> GetClanID()
	{
		return UniqueClanID.ToSharedRef();
	}

	void SetClanID(TSharedRef<const FUniqueNetId> ClanID)
	{
		UniqueClanID = ClanID;
	}

	void SetButtonCallback(FOnClicked InCallback)
	{
		ButtonCallbacks.Add(InCallback);
	}

	void SetButtonDescription(FText Description)
	{
		MessageDescriptions.Add(Description);
	}

	void SetButtonStyle(FName ButtonStyle)
	{
		ButtonStyles.Add(ButtonStyle);
	}


	void SetButtonResponseType(EResponseType::Type InType)
	{
		ButtonResponseTypes.Add(InType);
	}

	void SetMessageType(EMessageType::Type InType)
	{
		MessageType = InType;
	}

	void SetLaunchGameID(const FString& MessageID)
	{
		LaunchGameID = MessageID;
	}

	const FString& GetLauchGameID() const
	{
		return LaunchGameID;
	}

	EMessageType::Type GetMessageType()
	{
		return MessageType;
	}

	void SetRequesterName(const FString& InName)
	{
		RequesterName = InName;
	}

	const FString& GetRequesterName() const
	{
		return RequesterName;
	}

	void SetSelfHandle(bool bInSelfHandle)
	{
		bSelfHandle = bInSelfHandle;
	}

	void SetAutoAccept()
	{
		bAutoAccept = true;
	}

	const bool IsAutoAccepted() const
	{
		return bAutoAccept;
	}

	const bool IsSelfHandle() const
	{
		return bSelfHandle;
	}

	const TArray<FOnClicked>& GetCallbacks() const
	{
		return ButtonCallbacks;
	}

	const TArray<FText>& GetButtonDescriptions() const
	{
		return MessageDescriptions;
	}

	const TArray<EResponseType::Type>& GetButtonResponseTypes() const
	{
		return ButtonResponseTypes;
	}


	const TArray<FName>& GetButtonStyles() const
	{
		return ButtonStyles;
	}

	void SetHandled()
	{
		MessageType = EMessageType::MessageHandled;
	}

private:
	TArray<FOnClicked> ButtonCallbacks;

	TArray<EResponseType::Type> ButtonResponseTypes;

	TArray<FName> ButtonStyles;

	TArray<FText> MessageDescriptions;

	FString MessageConent;

	const TSharedPtr<const FUniqueNetId> UniqueFriendID;

	TSharedPtr<const FUniqueNetId> UniqueClanID;

	EMessageType::Type MessageType;

	FString RequesterName;

	bool bSelfHandle;

	bool bAutoAccept;

	FString LaunchGameID;
};
