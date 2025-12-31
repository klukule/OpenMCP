// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IFriendItem;
enum class ESendPartyInvitationCompletionResult;

namespace EChatMessageType
{
	enum Type : uint16;
}

namespace EOnlinePresenceState
{
	enum Type : uint8;
}

enum class ESendPartyInvitationCompletionResult;

class IChatDisplayService;
class IChatSettingsService;

class FFriendsAndChatLoginOptions
{
public:
	FFriendsAndChatLoginOptions(
		int32 InLocalUserIdx = 0,
		bool InbIsGame = false,
		bool InbChatRestricted = false,
		bool InbUgcRestricted = false)
		: LocalUserIdx(InLocalUserIdx)
		, bIsGame(InbIsGame)
		, bChatRestricted(InbChatRestricted)
		, bUgcRestricted(InbUgcRestricted) {}

	int32 LocalUserIdx;
	bool bIsGame;
	bool bChatRestricted;
	bool bUgcRestricted;
};

class IFriendsAndChatManager
{
public:
	virtual void Logout() = 0;

	virtual void Login(IOnlineSubsystem* InOnlineSub, const FFriendsAndChatLoginOptions& Options) = 0;

	virtual bool IsLoggedIn() = 0;

	virtual void SetOnline() = 0;

	virtual void SetAway() = 0;

	virtual void SetAllowTeamChat() = 0;

	virtual void SetOverridePresence(const FString& PresenceID) = 0;

	virtual void ClearOverridePresence() = 0;

	virtual TSharedPtr<IChatSettingsService> GetChatSettingsService() = 0;

	virtual TSharedRef<IChatDisplayService> GenerateChatDisplayService() = 0;

	virtual void InitializeSocialStyle(const struct FSocialStyle* InStyle) = 0;

	virtual void SetAnalyticsProvider(const TSharedPtr<IAnalyticsProvider>& AnalyticsProvider) = 0;

	virtual TSharedPtr<SWidget> GenerateChromeWidget(TSharedRef<IChatDisplayService> ChatDisplayService,
	                                                 TSharedRef<IChatSettingsService> InChatSettingsService,
	                                                 bool CombineChatAndPartyChat = false,
	                                                 bool bDisplayGlobalChat = false) = 0;

	virtual TSharedPtr<SWidget> GenerateFriendsListWidget(bool bIsWindowed = false) = 0;

	virtual TSharedPtr<SWidget> GenerateStatusWidget(bool ShowStatusOptions) = 0;

	virtual TSharedPtr<SWidget> GenerateChatWidget(TAttribute<FText> ActivationHintDelegate, EChatMessageType::Type MessageType, TSharedPtr<IFriendItem> FriendItem, TSharedPtr<SWindow> WindowPtr) = 0;


	virtual TSharedPtr<SWidget> GenerateFriendUserHeaderWidget(TSharedPtr<IFriendItem> FriendItem) = 0;

	virtual TSharedPtr<class IFriendsNavigationService> GetNavigationService() = 0;

	virtual TSharedPtr<class IChatNotificationService> GetNotificationService() = 0;

	virtual TSharedPtr<class IChatCommunicationService> GetCommunicationService() = 0;

	virtual TSharedPtr<class IGameAndPartyService> GetGameAndPartyService() = 0;

	virtual TSharedPtr<class IFriendsService> GetFriendsService() = 0;

	virtual void JoinGlobalChatRoom(const FString& RoomName, bool bJoinNow = false) = 0;

	virtual EOnlinePresenceState::Type GetOnlineStatus() = 0;

	virtual void AddApplicationViewModel(const FString AppId, TSharedPtr<class IFriendsApplicationViewModel> ApplicationViewModel) = 0;

	virtual void AddRecentPlayerNamespace(const FString& Namespace) = 0;

	virtual void ClearApplicationViewModels() = 0;

public:
	virtual ~IFriendsAndChatManager() {}
};
