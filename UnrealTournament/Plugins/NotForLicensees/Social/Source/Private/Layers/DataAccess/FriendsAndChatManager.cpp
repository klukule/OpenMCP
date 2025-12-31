// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "SFriendsContainer.h"
#include "SFriendUserHeader.h"
#include "SChatWindow.h"
#include "SInGameChat.h"
#include "SChatEntryWidget.h"
#include "SChatChrome.h"
#include "SNotificationList.h"
#include "SWindowTitleBar.h"
#include "SFriendUserHeader.h"

#include "ChatChromeViewModel.h"
#include "ChatChromeTabViewModel.h"
#include "FriendContainerViewModel.h"
#include "FriendViewModel.h"
#include "FriendsStatusViewModel.h"
#include "FriendsUserViewModel.h"
#include "ChatViewModel.h"
#include "ChatEntryViewModel.h"
#include "FriendRecentPlayerItems.h"
#include "FriendGameInviteItem.h"
#include "FriendPartyInviteItem.h"
#include "ClanRepository.h"
#include "IFriendList.h"
#include "FriendsNavigationService.h"
#include "ChatNotificationService.h"
#include "FriendsChatMarkupService.h"
#include "ChatDisplayService.h"
#include "ChatSettingsService.h"
#include "FriendsAndChatAnalytics.h"

#include "OSSScheduler.h"
#include "FriendsService.h"
#include "GameAndPartyService.h"
#include "FriendsFontStyleService.h"
#include "WebImageService.h"
#include "MessageSanitizerService.h"

#define LOCTEXT_NAMESPACE "FriendsAndChatManager"


FFriendsAndChatManager::FFriendsAndChatManager() :
	ExternalOnlineSubsystem(nullptr),
	bAllowTeamChat(false) {}

FFriendsAndChatManager::~FFriendsAndChatManager()
{
	Logout();
}

void FFriendsAndChatManager::Initialize(const FFriendsAndChatOptions& InOptions)
{
	SettingsService = FChatSettingsServiceFactory::Create();
	Analytics = FFriendsAndChatAnalyticsFactory::Create();
	OSSScheduler = FOSSSchedulerFactory::Create(Analytics);

	NotificationService = FChatNotificationServiceFactory::Create(SettingsService.ToSharedRef());

	WebImageService = FWebImageServiceFactory::Create();

	FriendsService = FFriendsServiceFactory::Create(OSSScheduler.ToSharedRef(), NotificationService.ToSharedRef(), WebImageService.ToSharedRef());

	NavigationService = FFriendsNavigationServiceFactory::Create(FriendsService.ToSharedRef(), InOptions.Game);

	GameAndPartyService = FGameAndPartyServiceFactory::Create(OSSScheduler.ToSharedRef(), FriendsService.ToSharedRef(), NotificationService.ToSharedRef(), InOptions.Game);

	MessageSanitzingService = FMessageSanitizerServiceFactory::Create();

	MessageService = FMessageServiceFactory::Create(OSSScheduler.ToSharedRef(), FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), NotificationService.ToSharedRef(), MessageSanitzingService.ToSharedRef(), SettingsService.ToSharedRef());

	FontService = FFriendsFontStyleServiceFactory::Create(SettingsService.ToSharedRef());


	FriendViewModelFactory = FFriendViewModelFactoryFactory::Create(NavigationService.ToSharedRef(), FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), WebImageService.ToSharedRef());
	FriendsListFactory = FFriendListFactoryFactory::Create(FriendViewModelFactory.ToSharedRef(), FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef());
	TSharedRef<IChatCommunicationService> CommunicationService = StaticCastSharedRef<IChatCommunicationService>(MessageService.ToSharedRef());
	MarkupServiceFactory = FFriendsChatMarkupServiceFactoryFactory::Create(CommunicationService, NavigationService.ToSharedRef(), FriendsListFactory.ToSharedRef(), GameAndPartyService.ToSharedRef(), FriendsService.ToSharedRef());

	ExternalOnlineSubsystem = InOptions.ExternalOnlineSub;
}

void FFriendsAndChatManager::Logout()
{
	if (OSSScheduler->IsLoggedIn())
	{
		GameAndPartyService->Logout();

		MessageService->Logout();

		FriendsService->OnAddToast().RemoveAll(this);
		FriendsService->Logout();

		OSSScheduler->Logout();

		CachedViewModel.Reset();
	}
}

void FFriendsAndChatManager::Login(IOnlineSubsystem* InOnlineSub, const FFriendsAndChatLoginOptions& Options)
{
	if (OSSScheduler->IsLoggedIn())
	{
		return;
	}

	OSSScheduler->Login(
		InOnlineSub,
		ExternalOnlineSubsystem,
		FOSSScheduler::FLoginOptions(
			Options.LocalUserIdx,
			Options.bIsGame,
			Options.bChatRestricted,
			Options.bUgcRestricted
		));

	if (OSSScheduler->IsLoggedIn())
	{
		FriendsService->Login();
		if (!FriendsService->OnAddToast().IsBound())
		{
			FriendsService->OnAddToast().AddSP(this, &FFriendsAndChatManager::AddFriendsToast);
		}

		MessageService->Login();
		GameAndPartyService->Login();

		FriendsService->QueryImportableFriends();
	}
}

bool FFriendsAndChatManager::IsLoggedIn()
{
	return OSSScheduler->IsLoggedIn();
}

void FFriendsAndChatManager::SetOnline()
{
	OSSScheduler->SetOnline();
}

void FFriendsAndChatManager::SetAway()
{
	OSSScheduler->SetAway();
}

void FFriendsAndChatManager::SetOverridePresence(const FString& PresenceID)
{
	OSSScheduler->SetOverridePresence(PresenceID);
}

void FFriendsAndChatManager::ClearOverridePresence()
{
	OSSScheduler->ClearOverridePresence();
}

void FFriendsAndChatManager::SetAllowTeamChat()
{
	bAllowTeamChat = true;
	GameAndPartyService->SetTeamChatEnabled(bAllowTeamChat);
}

EOnlinePresenceState::Type FFriendsAndChatManager::GetOnlineStatus()
{
	return OSSScheduler->GetOnlineStatus();
}

void FFriendsAndChatManager::AddApplicationViewModel(const FString AppId, TSharedPtr<IFriendsApplicationViewModel> InApplicationViewModel)
{
	GameAndPartyService->AddApplicationViewModel(AppId, InApplicationViewModel);
}

void FFriendsAndChatManager::ClearApplicationViewModels()
{
	GameAndPartyService->ClearApplicationViewModels();
}

void FFriendsAndChatManager::AddRecentPlayerNamespace(const FString& Namespace)
{
	FriendsService->AddRecentPlayerNamespace(Namespace);
}

void FFriendsAndChatManager::SetAnalyticsProvider(const TSharedPtr<IAnalyticsProvider>& AnalyticsProvider)
{
	Analytics->SetProvider(AnalyticsProvider);
}

void FFriendsAndChatManager::JoinGlobalChatRoom(const FChatRoomId& RoomName, bool bJoinNow)
{
	if (!RoomName.IsEmpty() && MessageService->IsInGlobalChat() == false)
	{
		if (bJoinNow)
		{
			MessageService->JoinPublicRoom(RoomName);
		}
		else
		{
			MessageService->AddPublicRoom(RoomName);
		}
	}
}

TSharedPtr<SWidget> FFriendsAndChatManager::GenerateFriendsListWidget(bool bIsWindowed)
{
	if (!FriendListWidget.IsValid())
	{
		if (!ClanRepository.IsValid())
		{
			ClanRepository = FClanRepositoryFactory::Create();
		}
		check(ClanRepository.IsValid())

		WebImageService->SetDefaultTitleIcon(&SocialStyle.SocialListStyle.FriendImageBrush);
		FontService->SetFontStyles(SocialStyle.SmallFontStyle, SocialStyle.NormalFontStyle, SocialStyle.LargeFontStyle, SocialStyle.ChatFontStyle);

		TSharedRef<FFriendContainerViewModel> ViewModel = FFriendContainerViewModelFactory::Create(FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), MessageService.ToSharedRef(), ClanRepository.ToSharedRef(), FriendsListFactory.ToSharedRef(), NavigationService.ToSharedRef(), WebImageService.ToSharedRef(), SettingsService.ToSharedRef());
		ViewModel->SetIsWindowed(bIsWindowed);

		SAssignNew(FriendListWidget, SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SFriendsContainer, FontService.ToSharedRef(), SettingsService.ToSharedRef(), ViewModel)
			.FriendStyle(&SocialStyle)
			.Method(EPopupMethod::UseCurrentWindow)
		]
		+ SOverlay::Slot()
		.HAlign(HAlign_Fill)
		.VAlign(VAlign_Bottom)
		[
			SAssignNew(FriendsNotificationBox, SNotificationList)
			.Font(SocialStyle.NormalFontStyle.FontNormal)
		];
	}

	NotificationService->OnNotificationsAvailable().Broadcast(false);
	return FriendListWidget;
}

TSharedPtr<SWidget> FFriendsAndChatManager::GenerateStatusWidget(bool ShowStatusOptions)
{
	if (ShowStatusOptions)
	{
		if (!ClanRepository.IsValid())
		{
			ClanRepository = FClanRepositoryFactory::Create();
		}
		check(ClanRepository.IsValid());

		TSharedRef<FFriendContainerViewModel> FriendsViewModel = FFriendContainerViewModelFactory::Create(FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), MessageService.ToSharedRef(), ClanRepository.ToSharedRef(), FriendsListFactory.ToSharedRef(), NavigationService.ToSharedRef(), WebImageService.ToSharedRef(), SettingsService.ToSharedRef());

		TSharedPtr<SWidget> HeaderWidget = SNew(SBox);

		return HeaderWidget;
	}

	return SNew(SFriendUserHeader, FFriendsUserViewModelFactory::Create(FriendsService.ToSharedRef(), WebImageService.ToSharedRef()))
		.ShowPresenceBrush(false)
		.FriendStyle(&SocialStyle)
		.FontStyle(&SocialStyle.NormalFontStyle);
}

TSharedPtr<SWidget> FFriendsAndChatManager::GenerateChatWidget(TAttribute<FText> ActivationHintDelegate, EChatMessageType::Type MessageType, TSharedPtr<IFriendItem> FriendItem, TSharedPtr<SWindow> WindowPtr)
{
	TSharedRef<FChatDisplayService> ChatDisplayService = FChatDisplayServiceFactory::Create(MessageService.ToSharedRef());
	ChatDisplayService->SetIsWindowed(true);

	TSharedPtr<FChatEntryViewModel> ChatEntryViewModel = FChatEntryViewModelFactory::Create(MessageService.ToSharedRef(), ChatDisplayService, nullptr, GameAndPartyService.ToSharedRef());

	TSharedPtr<FChatViewModel> ViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Windowed);
	ViewModel->SetChannelFlags(MessageType);
	ViewModel->Initialize(false);

	ChatEntryViewModel->SetChatViewModel(ViewModel.ToSharedRef());

	if (FriendItem.IsValid())
	{
		TSharedPtr<FSelectedFriend> NewFriend;
		NewFriend = MakeShareable(new FSelectedFriend());
		NewFriend->DisplayName = FText::FromString(FriendItem->GetName());
		NewFriend->UserID = FriendItem->GetUniqueID();
		ViewModel->SetWhisperFriend(NewFriend);
	}

	ViewModel->SetIsActive(true);
	ViewModel->SetOutgoingMessageChannel(MessageType);
	ViewModel->RefreshMessages();

	FontService->SetFontStyles(SocialStyle.SmallFontStyle, SocialStyle.NormalFontStyle, SocialStyle.LargeFontStyle, SocialStyle.ChatFontStyle);

	TSharedPtr<SChatWindow> ChatWidget = SNew(SChatWindow, ViewModel.ToSharedRef(), FontService.ToSharedRef())
		.FriendStyle(&SocialStyle)
		.Method(EPopupMethod::UseCurrentWindow);

	TSharedPtr<SVerticalBox> ChatContainer =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		[
			ChatWidget.ToSharedRef()
		]
		+ SVerticalBox::Slot()
		.VAlign(VAlign_Bottom)
		.Padding(SocialStyle.ChatStyle.ChatEntryPadding)
		.AutoHeight()
		[
			SNew(SChatEntryWidget, ChatEntryViewModel.ToSharedRef(), FontService.ToSharedRef())
			.FriendStyle(&SocialStyle)
			.HintText(FText::GetEmpty())
		];

	if (WindowPtr.IsValid())
	{
		WindowPtr->GetOnWindowActivatedEvent().AddSP(ChatWidget.Get(), &SChatWindow::HandleWindowActivated);
		WindowPtr->GetOnWindowDeactivatedEvent().AddSP(ChatWidget.Get(), &SChatWindow::HandleWindowDeactivated);
	}

	return ChatContainer;
}

TSharedPtr<SWidget> FFriendsAndChatManager::GenerateFriendUserHeaderWidget(TSharedPtr<IFriendItem> FriendItem)
{
	if (FriendItem.IsValid())
	{
		TSharedPtr<FSelectedFriend> NewFriend;
		NewFriend = MakeShareable(new FSelectedFriend());
		NewFriend->DisplayName = FText::FromString(FriendItem->GetName());
		NewFriend->UserID = FriendItem->GetUniqueID();
		return SNew(SFriendUserHeader, FriendItem.ToSharedRef()).FriendStyle(&SocialStyle).FontStyle(&SocialStyle.NormalFontStyle).ShowUserName(true).Visibility(EVisibility::HitTestInvisible);
	}
	return nullptr;
}

void FFriendsAndChatManager::AddFriendsToast(const FText Message)
{
	if (FriendsNotificationBox.IsValid())
	{
		FNotificationInfo Info(Message);
		Info.ExpireDuration = 2.0f;
		Info.bUseLargeFont = false;
		FriendsNotificationBox->AddNotification(Info);
	}
}

TSharedPtr<IFriendsNavigationService> FFriendsAndChatManager::GetNavigationService()
{
	return NavigationService;
}

TSharedPtr<IChatNotificationService> FFriendsAndChatManager::GetNotificationService()
{
	return NotificationService;
}

TSharedPtr<IChatCommunicationService> FFriendsAndChatManager::GetCommunicationService()
{
	return MessageService;
}

TSharedPtr<IGameAndPartyService> FFriendsAndChatManager::GetGameAndPartyService()
{
	return GameAndPartyService;
}

TSharedPtr<IFriendsService> FFriendsAndChatManager::GetFriendsService()
{
	return FriendsService;
}

TSharedRef<IChatDisplayService> FFriendsAndChatManager::GenerateChatDisplayService()
{
	return FChatDisplayServiceFactory::Create(MessageService.ToSharedRef());
}

TSharedPtr<IChatSettingsService> FFriendsAndChatManager::GetChatSettingsService()
{
	return SettingsService;
}

TSharedPtr<SWidget> FFriendsAndChatManager::GenerateChromeWidget(TSharedRef<IChatDisplayService> InChatDisplayService, TSharedRef<IChatSettingsService> InChatSettingsService, bool CombineGameAndPartyChat, bool bDisplayGlobalChat)
{
	TSharedRef<FChatDisplayService> ChatDisplayService = StaticCastSharedRef<FChatDisplayService>(InChatDisplayService);

	if (ChatDisplayService->HideChatChrome())
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("DisableInGameChat")) == true)
		{
			return SNew(SHorizontalBox)
				.Visibility(EVisibility::Collapsed);
		}
	}

	GameAndPartyService->SetShouldCombineGameChatIntoPartyTab(CombineGameAndPartyChat);

	TSharedRef<FFriendsChatMarkupService> MarkupService = MarkupServiceFactory->Create(true, bDisplayGlobalChat, bAllowTeamChat, ChatDisplayService);

	if (ChatDisplayService->GetCustomSlashCommands().Num())
	{
		MarkupService->AddCustomSlashMarkupCommand(ChatDisplayService->GetCustomSlashCommands());
	}

	if (ChatDisplayService->GetTeamCommsCommands().Num())
	{
		MarkupService->AddTeamCommsCommand(ChatDisplayService->GetTeamCommsCommands());
	}

	TSharedPtr<FChatEntryViewModel> ChatEntryViewModel = FChatEntryViewModelFactory::Create(MessageService.ToSharedRef(), ChatDisplayService, MarkupService, GameAndPartyService.ToSharedRef());

	TSharedPtr<FChatChromeViewModel> ViewModel = FChatChromeViewModelFactory::Create(NavigationService.ToSharedRef(), GameAndPartyService.ToSharedRef(), ChatDisplayService, InChatSettingsService, ChatEntryViewModel.ToSharedRef(), MarkupService, MessageService.ToSharedRef());

	if (ChatDisplayService->HideChatChrome())
	{
		TSharedRef<FChatViewModel> CombinedChatViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Base);
		CombinedChatViewModel->SetDefaultOutgoingChannel(EChatMessageType::Combined);
		CombinedChatViewModel->SetDefaultChannelFlags(EChatMessageType::Whisper | EChatMessageType::Admin | EChatMessageType::Team | EChatMessageType::Party | EChatMessageType::GameAdmin);
		CombinedChatViewModel->Initialize(true);
		CombinedChatViewModel->SetCustomDecorators(ChatDisplayService->GetCustomDecorators());
		ViewModel->AddTab(FChatChromeTabViewModelFactory::Create(CombinedChatViewModel));
	}
	else
	{
		if (bDisplayGlobalChat)
		{
			TSharedRef<FChatViewModel> GlobalChatViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Base);
			GlobalChatViewModel->SetDefaultOutgoingChannel(EChatMessageType::Global);
			GlobalChatViewModel->SetDefaultChannelFlags(EChatMessageType::Global | EChatMessageType::Party | EChatMessageType::Whisper | EChatMessageType::Game | EChatMessageType::Admin | EChatMessageType::GameAdmin);
			GlobalChatViewModel->Initialize(true);
			GlobalChatViewModel->SetCustomDecorators(ChatDisplayService->GetCustomDecorators());
			ViewModel->AddTab(FChatChromeTabViewModelFactory::Create(GlobalChatViewModel));
		}
		TSharedRef<FChatViewModel> PartyChatViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Base);
		PartyChatViewModel->SetDefaultOutgoingChannel(EChatMessageType::Party);
		PartyChatViewModel->SetDefaultChannelFlags(EChatMessageType::Party | EChatMessageType::Whisper | EChatMessageType::Game | EChatMessageType::Admin | EChatMessageType::GameAdmin);
		PartyChatViewModel->Initialize(true);
		PartyChatViewModel->SetCustomDecorators(ChatDisplayService->GetCustomDecorators());

		if (bAllowTeamChat)
		{
			TSharedRef<FChatViewModel> TeamChatViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Base);
			TeamChatViewModel->SetDefaultOutgoingChannel(EChatMessageType::Team);
			TeamChatViewModel->SetDefaultChannelFlags(EChatMessageType::Team | EChatMessageType::Whisper | EChatMessageType::Admin | EChatMessageType::GameAdmin);
			TeamChatViewModel->Initialize(true);
			TeamChatViewModel->SetCustomDecorators(ChatDisplayService->GetCustomDecorators());
			ViewModel->AddTab(FChatChromeTabViewModelFactory::Create(TeamChatViewModel));
		}

		TSharedRef<FChatViewModel> WhisperChatViewModel = FChatViewModelFactory::Create(FriendViewModelFactory.ToSharedRef(), MessageService.ToSharedRef(), NavigationService.ToSharedRef(), ChatDisplayService, FriendsService.ToSharedRef(), GameAndPartyService.ToSharedRef(), SettingsService.ToSharedRef(), EChatViewModelType::Base);
		WhisperChatViewModel->SetDefaultOutgoingChannel(EChatMessageType::Whisper);
		WhisperChatViewModel->SetDefaultChannelFlags(EChatMessageType::Whisper | EChatMessageType::Admin | EChatMessageType::GameAdmin);
		WhisperChatViewModel->Initialize(true);
		WhisperChatViewModel->SetCustomDecorators(ChatDisplayService->GetCustomDecorators());

		if (!bDisplayGlobalChat)
		{
			WhisperChatViewModel->SetIsActive(true);
		}

		ViewModel->AddTab(FChatChromeTabViewModelFactory::Create(PartyChatViewModel));
		ViewModel->AddTab(FChatChromeTabViewModelFactory::Create(WhisperChatViewModel));
	}

	TSharedPtr<SWidget> ChatWindow;

	FontService->SetFontStyles(SocialStyle.SmallFontStyle, SocialStyle.NormalFontStyle, SocialStyle.LargeFontStyle, SocialStyle.ChatFontStyle);

	if (ChatDisplayService->HideChatChrome())
	{
		ChatWindow = SNew(SInGameChat, ViewModel.ToSharedRef(), FontService.ToSharedRef())
			.FriendStyle(&SocialStyle);
	}
	else
	{
		ChatWindow = SNew(SChatChrome, ViewModel.ToSharedRef(), FontService.ToSharedRef())
			.FriendStyle(&SocialStyle);
	}

	ChatWindow->SetVisibility(EVisibility::SelfHitTestInvisible);
	return ChatWindow;
}

void FFriendsAndChatManager::InitializeSocialStyle(const FSocialStyle* InStyle)
{
	if (InStyle)
	{
		SocialStyle = *InStyle;
	}
	FSocialStyleModule::Initialize(SocialStyle);
}

#undef LOCTEXT_NAMESPACE
