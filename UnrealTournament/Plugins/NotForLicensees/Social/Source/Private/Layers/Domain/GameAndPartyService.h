// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FGameAndPartyService
	: public IGameAndPartyService
	, public TSharedFromThis<FGameAndPartyService>
{
public:
	virtual ~FGameAndPartyService() {};

	virtual void Login() = 0;
	virtual void Logout() = 0;


	virtual int32 GetFilteredGameInviteList(TArray<TSharedPtr<IFriendItem>>& OutFriendsList) const = 0;

	virtual TSharedPtr<const FOnlinePartyId> GetActivePartyId() const = 0;

	virtual FChatRoomId GetPartyChatRoomId() const = 0;

	virtual FChatRoomId GetTeamChatRoomId() const = 0;

	virtual void RejectGameInvite(const TSharedPtr<IFriendItem>& FriendItem) = 0;

	virtual void AcceptGameInvite(const TSharedPtr<IFriendItem>& FriendItem) override = 0;

	virtual void SendGameInvite(const TSharedPtr<IFriendItem>& FriendItem) = 0;

	virtual void SendGameInvite(const FUniqueNetId& ToUser) = 0;

	virtual bool SendPartyInvite(const FUniqueNetId& ToUser) override = 0;

	virtual bool IsInGameSession() const = 0;

	virtual void SetShouldCombineGameChatIntoPartyTab(bool bShouldCombine) = 0;

	virtual bool ShouldCombineGameChatIntoPartyTab() const = 0;

	virtual bool ShouldUseGameChatForPartyOutput() = 0;

	virtual void SetTeamChatEnabled(bool bEnable) = 0;

	virtual bool IsTeamChatEnabled() const = 0;

	virtual bool IsInTeamChat() const = 0;

	virtual bool IsInGameChat() const override = 0;

	virtual bool IsLiveStreaming() const = 0;

	virtual void DisablePartyChat() override = 0;

	virtual void EnableGameChat() override = 0;

	virtual void DisableGameChat() override = 0;

	virtual bool IsFriendInSameSession(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual bool IsFriendInSameParty(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual bool CanInviteToParty() const = 0;

	virtual bool IsInJoinableParty() const = 0;

	virtual bool IsInJoinableGameSession() const = 0;

	virtual bool JoinGameAllowed(const FString& AppId) = 0;

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo(const TSharedPtr<const IFriendItem>& FriendItem) const = 0;

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const = 0;

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId(FString SessionID) const = 0;

	virtual bool IsLocalPlayerInActiveParty() const = 0;

	virtual bool IsLocalPlayerOnPCPlatform() const = 0;

	virtual void AddApplicationViewModel(const FString AppId, TSharedPtr<IFriendsApplicationViewModel> InApplicationViewModel) = 0;

	virtual void ClearApplicationViewModels() = 0;

	virtual FString GetSystemAppId() const = 0;

	virtual bool IsInLauncher() const = 0;

	virtual void NotifyJoinPartyFail() = 0;

	virtual bool GetCharacterName(const TSharedRef<const FUniqueNetId>& CheckID, FString& OutCharacterName) = 0;

	DECLARE_EVENT(FGameAndPartyService, FOnGameInvitesUpdated)
	virtual FOnGameInvitesUpdated& OnGameInvitesUpdated() = 0;

	DECLARE_EVENT(FGameAndPartyService, FOnPartyChatChangedEvent)
	virtual FOnPartyChatChangedEvent& OnPartyChatChanged() = 0;

	DECLARE_EVENT(FGameAndPartyService, FOnGameChatChangedEvent)
	virtual FOnGameChatChangedEvent& OnGameChatChanged() = 0;

	DECLARE_EVENT_OneParam(FGameAndPartyService, FOnTeamChatChangedEvent, bool /*enabled*/)
	virtual FOnTeamChatChangedEvent& OnTeamChatChanged() = 0;

	DECLARE_EVENT_OneParam(FGameAndPartyService, FOnPartyMemberJoinedEvent, const FString&)
	virtual FOnPartyMemberJoinedEvent& OnPartyMemberJoined() = 0;

	DECLARE_EVENT_TwoParams(FGameAndPartyService, FOnPartyMemberExitedEvent, const FString&, const EMemberExitedReason /*Reason*/)
	virtual FOnPartyMemberExitedEvent& OnPartyMemberExited() = 0;
};

FACTORY(TSharedRef< FGameAndPartyService >, FGameAndPartyService, const TSharedRef<class FOSSScheduler>& OSSScheduler, const TSharedRef<class FFriendsService>& FriendsService, const TSharedRef<class FChatNotificationService>& NotificationService, bool bIsInGame);
