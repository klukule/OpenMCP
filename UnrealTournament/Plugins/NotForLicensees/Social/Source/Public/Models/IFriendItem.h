// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "FriendsAndChatMessage.h"
#include "IUserInfo.h"

namespace EFriendActionType
{
	enum Type : uint8
	{
		AcceptFriendRequest,
		IgnoreFriendRequest,
		DeclineFriendRequest,
		CancelFriendRequest,

		Chat,
		JoinGame,
		DeclineGame,
		InviteToGame,
		RemoveFriend,

		SendFriendRequest,
		BlockPlayerRequest,
		UnblockPlayerRequest,
		MutePlayerRequest,
		UnmutePlayerRequest,
		Updating,
		Import,
		MAX_None,
	};

	inline FText ToText(EFriendActionType::Type State)
	{
		switch (State)
		{
		case AcceptFriendRequest: return NSLOCTEXT("FriendsList", "AcceptFriendRequest", "Accept");
		case IgnoreFriendRequest: return NSLOCTEXT("FriendsList", "IgnoreFriendRequest", "Ignore");
		case DeclineFriendRequest: return NSLOCTEXT("FriendsList", "DeclineFriendRequest", "Decline");
		case CancelFriendRequest: return NSLOCTEXT("FriendsList", "CancelRequest", "Cancel");
		case BlockPlayerRequest: return NSLOCTEXT("FriendsList", "BlockFriend", "Block");
		case UnblockPlayerRequest: return NSLOCTEXT("FriendsList", "UnblockFriend", "Unblock");
		case MutePlayerRequest: return NSLOCTEXT("FriendsList", "MuteFriend", "Mute");
		case UnmutePlayerRequest: return NSLOCTEXT("FriendsList", "UnmuteFriend", "Unmute");
		case RemoveFriend: return NSLOCTEXT("FriendsList", "RemoveFriend", "Remove Friend");
		case JoinGame: return NSLOCTEXT("FriendsList", "JoinGame", "Join Party");
		case DeclineGame: return NSLOCTEXT("FriendsList", "DeclineGame", "Decline Invite");
		case InviteToGame: return NSLOCTEXT("FriendsList", "Invite to game", "Invite to Party");
		case SendFriendRequest: return NSLOCTEXT("FriendsList", "SendFriendRequst", "Send Friend Request");
		case Updating: return NSLOCTEXT("FriendsList", "Updating", "Updating");
		case Chat: return NSLOCTEXT("FriendsList", "Whisper", "Whisper");
		case Import: return NSLOCTEXT("FriendsList", "Import", "Import");

		default: return FText::GetEmpty();
		}
	}

	inline FString ToAnalyticString(EFriendActionType::Type State)
	{
		static const FString FriendRequestIgnored = TEXT("Ignored");
		static const FString FriendRequestDeclined = TEXT("Declined");
		static const FString FriendRequestCancelled = TEXT("Cancelled");
		static const FString FriendBlocked = TEXT("Blocked");
		static const FString FriendUnblocked = TEXT("Unblocked");
		static const FString FriendMuted = TEXT("Mute");
		static const FString FriendUnmuted = TEXT("Unmute");
		static const FString FriendRemoved = TEXT("Removed");

		switch (State)
		{
		case IgnoreFriendRequest: return FriendRequestIgnored;
		case DeclineFriendRequest: return FriendRequestDeclined;
		case CancelFriendRequest: return FriendRequestCancelled;
		case BlockPlayerRequest: return FriendBlocked;
		case UnblockPlayerRequest: return FriendUnblocked;
		case MutePlayerRequest: return FriendMuted;
		case UnmutePlayerRequest: return FriendUnmuted;

		default: return FriendRemoved;
		}
	}
};

class IFriendItem
	: public IUserInfo, public TSharedFromThis<IFriendItem>
{
public:
	virtual bool IsPCPlatform() const { return false; }

	virtual const TSharedPtr<FOnlineUser> GetOnlineUser() const = 0;

	virtual const TSharedPtr<FOnlineFriend> GetOnlineFriend() const = 0;

	virtual const FText GetFriendLocation() const = 0;

	virtual FDateTime GetLastSeen() const = 0;

	virtual const bool IsOnline() const = 0;

	virtual bool IsGameJoinable() const = 0;

	virtual bool IsInParty() const = 0;

	virtual bool CanJoinParty() const = 0;

	virtual bool CanInvite() const = 0;

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const = 0;

	virtual TSharedPtr<class IOnlinePartyJoinInfo> GetPartyJoinInfo() const = 0;

	virtual const TSharedRef<const FUniqueNetId> GetUniqueID() const = 0;

	virtual const EFriendsDisplayLists::Type GetListType() const = 0;

	virtual void SetOnlineFriend(TSharedPtr<FOnlineFriend> InOnlineFriend) = 0;

	virtual void SetOnlineUser(TSharedPtr<FOnlineUser> InOnlineFriend) = 0;

	virtual void ClearUpdated() = 0;

	virtual bool IsUpdated() = 0;

	virtual void SetPendingInvite() = 0;

	virtual void SetPendingAccept() = 0;

	virtual void SetPendingDelete() = 0;

	virtual bool IsPendingDelete() const = 0;

	virtual bool IsPendingAccepted() const = 0;

	virtual bool IsGameRequest() const = 0;

	virtual void SetPendingAction(EFriendActionType::Type InPendingAction)
	{
		PendingActionType = InPendingAction;
	}

	virtual EFriendActionType::Type GetPendingAction()
	{
		return PendingActionType;
	}

	virtual void SetChachedOnline(bool InIsOnline)
	{
		CachedOnline = InIsOnline;
	}

	virtual bool IsCachedOnline()
	{
		return CachedOnline;
	}

	virtual void SetCachedAppID(const FString& AppID)
	{
		CachedAppID = AppID;
	}

	virtual const FString& GetCachedAppID()
	{
		return CachedAppID;
	}

	virtual EInviteStatus::Type GetInviteStatus() = 0;

	virtual void SetWebImageService(const TSharedRef<class FWebImageService>& WebImageService) = 0;

	virtual void SetCharacterName(FString InCharacterName)
	{
		CharacterName = InCharacterName;
	}

	virtual FString GetCharacterName()
	{
		return CharacterName;
	}

	IFriendItem()
		: PendingActionType(EFriendActionType::MAX_None)
		, CachedOnline(false) {}

private:
	EFriendActionType::Type PendingActionType;
	FString CharacterName;
	bool CachedOnline;
	FString CachedAppID;

public:
	virtual ~IFriendItem() {}
};
