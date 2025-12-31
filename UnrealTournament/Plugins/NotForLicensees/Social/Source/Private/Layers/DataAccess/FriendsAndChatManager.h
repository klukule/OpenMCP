// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

namespace EFindFriendResult
{
	enum Type
	{
		Success,
		NotFound,
		AlreadyFriends,
		FriendsPending,
		AddingSelfFail
	};

	static const TCHAR* ToString(const EFindFriendResult::Type& Type)
	{
		switch (Type)
		{
		case Success:
			return TEXT("Success");
		case NotFound:
			return TEXT("NotFound");
		case AlreadyFriends:
			return TEXT("AlreadyFriends");
		case FriendsPending:
			return TEXT("FriendsPending");
		case AddingSelfFail:
			return TEXT("AddingSelfFail");
		default:
			return TEXT("");
		};
	}
};

class FFriendsAndChatOptions
{
public:
	bool Game;
	IOnlineSubsystem* ExternalOnlineSub;
};

class FFriendsAndChatManager
	: public IFriendsAndChatManager
	, public TSharedFromThis<FFriendsAndChatManager>
{
public:
	FFriendsAndChatManager();
	~FFriendsAndChatManager();

	void Initialize(const FFriendsAndChatOptions& InOptions);

public:
	virtual void Logout() override;
	virtual void Login(IOnlineSubsystem* InOnlineSub, const FFriendsAndChatLoginOptions& Options) override;
	virtual bool IsLoggedIn() override;
	virtual void SetOnline() override;
	virtual void SetAway() override;
	virtual void SetOverridePresence(const FString& PresenceID) override;
	virtual void ClearOverridePresence() override;
	virtual void SetAllowTeamChat() override;
	virtual EOnlinePresenceState::Type GetOnlineStatus() override;
	virtual void AddApplicationViewModel(const FString AppId, TSharedPtr<IFriendsApplicationViewModel> ApplicationViewModel) override;
	virtual void AddRecentPlayerNamespace(const FString& Namespace) override;
	virtual void ClearApplicationViewModels() override;
	virtual TSharedRef<IChatDisplayService> GenerateChatDisplayService() override;
	virtual TSharedPtr<IChatSettingsService> GetChatSettingsService() override;
	virtual TSharedPtr<SWidget> GenerateChromeWidget(TSharedRef<IChatDisplayService> ChatViewModel,
	                                                 TSharedRef<IChatSettingsService> ChatSettingsService,
	                                                 bool CombineChatAndPartyChat = false,
	                                                 bool bDisplayGlobalChat = false) override;
	virtual void InitializeSocialStyle(const struct FSocialStyle* InStyle) override;
	virtual void SetAnalyticsProvider(const TSharedPtr<IAnalyticsProvider>& AnalyticsProvider) override;
	virtual TSharedPtr<SWidget> GenerateFriendsListWidget(bool bIsWindowed = false) override;
	virtual TSharedPtr<SWidget> GenerateStatusWidget(bool ShowStatusOptions) override;
	virtual TSharedPtr<SWidget> GenerateChatWidget(TAttribute<FText> ActivationHintDelegate, EChatMessageType::Type MessageType, TSharedPtr<IFriendItem> FriendItem, TSharedPtr<SWindow> WindowPtr) override;
	virtual TSharedPtr<SWidget> GenerateFriendUserHeaderWidget(TSharedPtr<IFriendItem> FriendItem) override;
	virtual TSharedPtr<class IFriendsNavigationService> GetNavigationService() override;
	virtual TSharedPtr<class IChatNotificationService> GetNotificationService() override;
	virtual TSharedPtr<class IChatCommunicationService> GetCommunicationService() override;
	virtual TSharedPtr<class IGameAndPartyService> GetGameAndPartyService() override;
	virtual TSharedPtr<class IFriendsService> GetFriendsService() override;
	virtual void JoinGlobalChatRoom(const FChatRoomId& RoomName, bool JoinNow) override;

private:
	void ShutdownManager();

	void AddFriendsToast(const FText Message);

private:
	TArray<TSharedPtr<FFriendsAndChatMessage>> NotificationMessages;

	IOnlineSubsystem* ExternalOnlineSubsystem;

	TSharedPtr<class FMessageService> MessageService;
	TSharedPtr<class FFriendsNavigationService> NavigationService;
	TSharedPtr<class FChatNotificationService> NotificationService;
	TSharedPtr<class IFriendViewModelFactory> FriendViewModelFactory;
	TSharedPtr<class IFriendListFactory> FriendsListFactory;
	TSharedPtr<class IFriendsChatMarkupServiceFactory> MarkupServiceFactory;
	TSharedPtr<class FGameAndPartyService> GameAndPartyService;
	TSharedPtr<class FFriendsService> FriendsService;
	TSharedPtr<class FMessageSanitizerService> MessageSanitzingService;
	TSharedPtr<class FOSSScheduler> OSSScheduler;
	TSharedPtr<class FWebImageService> WebImageService;
	TSharedPtr<class FFriendsFontStyleService> FontService;
	TSharedPtr<class FChatSettingsService> SettingsService;

	TSharedPtr<class IClanRepository> ClanRepository;

	bool bAllowTeamChat;

	TSharedPtr<SWidget> FriendListWidget;

	FSocialStyle SocialStyle;

	TSharedPtr<SNotificationList> FriendsNotificationBox;
	TSharedPtr<class FChatChromeViewModel> CachedViewModel;

private:
	TSharedPtr<class FFriendsAndChatAnalytics> Analytics;
};
