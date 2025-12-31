#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineSubsystemMcp.h"

#include "AnalyticsBuildType.h"
#include "HttpModule.h"
#include "OnlineHttpRequest.h"
#include "OnlineNotificationHandler.h"
#include "OnlineNotificationTransportManager.h"
#include "OnlineNotificationTransportXmpp.h"
#include "XmppModule.h"

// --------------------------------------------------------------------------
// FOnlineRetryManager

class FOnlineRetryManager : public FHttpRetrySystem::FManager
{
public:
	FOnlineRetryManager() : FManager(FHttpRetrySystem::FRetryLimitCountSetting::Unused(), FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting::Unused()) {}

	TSharedRef<FOnlineHttpRequest> CreateOnlineHttpRequest(const FHttpRetrySystem::FRetryLimitCountSetting& InRetryLimitCountOverride, const FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting& InRetryTimeoutRelativeSecondsOverride, const FHttpRetrySystem::FRetryResponseCodes& InRetryResponseCode)
	{
		return MakeShared<FOnlineHttpRequest>(*this, InRetryLimitCountOverride, InRetryTimeoutRelativeSecondsOverride, InRetryResponseCode);
	}
};

// --------------------------------------------------------------------------
// FOnlineHttpRequest

FOnlineHttpRequest::FOnlineHttpRequest(class FOnlineRetryManager& InManager, const FHttpRetrySystem::FRetryLimitCountSetting& InRetryLimitCountOverride, const FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting& InRetryTimeoutRelativeSecondsOverride, const FHttpRetrySystem::FRetryResponseCodes& InRetryResponseCodes)
	: FRequest(InManager, FHttpModule::Get().CreateRequest(), InRetryLimitCountOverride, InRetryTimeoutRelativeSecondsOverride, InRetryResponseCodes) {}


// --------------------------------------------------------------------------
// FOnlineSubsystemMcp

bool FOnlineSubsystemMcp::IsEnabled()
{
	bool bEnableMcp = false;
	GConfig->GetBool(TEXT("OnlineSubsystemMcp"), TEXT("bEnabled"), bEnableMcp, GEngineIni);
	if (!bEnableMcp) return false;

	return !FParse::Param(FCommandLine::Get(),TEXT("NOMCP"));
}

FOnlineSubsystemMcp::FOnlineSubsystemMcp(FName InInstanceName)
	: FOnlineSubsystemImpl(InInstanceName) {}

bool FOnlineSubsystemMcp::Init()
{
	SetupServiceTracking();

	HttpRetryManager = MakeShared<FOnlineRetryManager>();

	float HttpRetryForceFailRate = 0.0f;
	if (FParse::Value(FCommandLine::Get(), TEXT("httpretryforcefailrate="), HttpRetryForceFailRate)) ForceHttpFailRate(HttpRetryForceFailRate);

	OnlineAsyncTaskThreadRunnable = new FOnlineAsyncTaskManagerMcp(this);
	check(OnlineAsyncTaskThreadRunnable);
	OnlineAsyncTaskThread = FRunnableThread::Create(OnlineAsyncTaskThreadRunnable, *FString::Printf(TEXT("OnlineAsyncTaskThreadMcp %s"), *InstanceName.ToString()), 128 * 1024, TPri_Normal);
	check(OnlineAsyncTaskThread);
	UE_LOG_ONLINE(Verbose, TEXT("Created thread (ID:%d)."), OnlineAsyncTaskThread->GetThreadID());

	McpTime = MakeShared<FOnlineTimeMcp, ESPMode::ThreadSafe>(this);

	McpGameService = MakeShared<FGameServiceMcp, ESPMode::ThreadSafe>(this, TEXT("OnlineSubsystemMcp.GameServiceMcp"));
	InitService(McpGameService);

	McpIdentity = MakeShared<FOnlineIdentityMcp, ESPMode::ThreadSafe>(this);
	InitService(McpIdentity);

	McpUserCloud = MakeShared<FOnlineUserCloudMcp, ESPMode::ThreadSafe>(this);
	InitService(McpUserCloud);

	McpSessions = MakeShared<FOnlineSessionMcp, ESPMode::ThreadSafe>(this);
	InitService(McpSessions);

	McpEntitlements = MakeShared<FOnlineEntitlementsMcp, ESPMode::ThreadSafe>(this);
	InitService(McpEntitlements);

	McpBuildInfoServiceV2 = MakeShared<FOnlineBuildInfoServiceMcpV2, ESPMode::ThreadSafe>(this);
	InitService(McpBuildInfoServiceV2);

	McpCatalogService = MakeShared<FOnlineCatalogServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpCatalogService);

	McpPriceEngineService = MakeShared<FOnlinePriceEngineServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpPriceEngineService);

	McpEulaService = MakeShared<FOnlineEulaServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpEulaService);

	McpOrderService = MakeShared<FOnlineOrderServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpOrderService);

	McpPaymentService = MakeShared<FOnlinePaymentServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpPaymentService);

	McpStore = MakeShared<FOnlineStoreMcp, ESPMode::ThreadSafe>(this);
	InitService(McpStore);

	McpPurchase = MakeShared<FOnlinePurchaseMcp, ESPMode::ThreadSafe>(this);
	InitService(McpPurchase);

	McpServiceAvailability = MakeShared<FOnlineServiceAvailabilityMcp, ESPMode::ThreadSafe>(this);
	InitService(McpServiceAvailability);

	McpGameAccess = MakeShared<FOnlineGameAccessMcp, ESPMode::ThreadSafe>(this);
	InitService(McpGameAccess);

	McpAccess = MakeShared<FOnlineAccessMcp, ESPMode::ThreadSafe>(this);
	InitService(McpAccess);

	McpConnectionStatusService = MakeShared<FOnlineConnectionStatusMcp, ESPMode::ThreadSafe>(this);
	InitService(McpConnectionStatusService);

	McpAccountMapping = MakeShared<FOnlineAccountMappingMcp, ESPMode::ThreadSafe>(this);
	InitService(McpAccountMapping);

	McpTitleFile = MakeShared<FOnlineTitleFileMcp, ESPMode::ThreadSafe>(this);
	InitService(McpTitleFile);

	McpFriends = MakeShared<FOnlineFriendsMcp, ESPMode::ThreadSafe>(this);
	InitService(McpFriends);

	McpParty = MakeShared<FOnlinePartySystemMcp, ESPMode::ThreadSafe>(this);
	InitService(McpParty);

	McpGroups = MakeShared<FOnlineGroupsMcp, ESPMode::ThreadSafe>(this);
	InitService(McpGroups);

	McpUsers = MakeShared<FOnlineUsersMcp, ESPMode::ThreadSafe>(this);
	InitService(McpUsers);

	McpMessages = MakeShared<FOnlineMessagesMcp, ESPMode::ThreadSafe>(this);
	InitService(McpMessages);

	McpPresence = MakeShared<FOnlinePresenceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpPresence);

	McpChat = MakeShared<FOnlineChatMcp, ESPMode::ThreadSafe>(this);
	InitService(McpChat);

	McpPersona = MakeShared<FOnlinePersonaMcp, ESPMode::ThreadSafe>(this);
	InitService(McpPersona);

	McpImageService = MakeShared<FOnlineImageServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpImageService);

	McpWaitingRoom = MakeShared<FOnlineWaitingRoomMcp, ESPMode::ThreadSafe>(this);
	InitService(McpWaitingRoom);

	McpCodeRedemption = MakeShared<FOnlineCodeRedemptionServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpCodeRedemption);

	McpStompConnectionManager = MakeShared<FOnlineStompConnectionManagerMcp, ESPMode::ThreadSafe>(this);
	InitService(McpStompConnectionManager);

	McpContentControlsService = MakeShared<FOnlineContentControlsServiceMcp, ESPMode::ThreadSafe>(this);
	InitService(McpContentControlsService);

	bool bNotificationHandlerEnabled = false;
	GConfig->GetBool(TEXT("OnlineSubsystemMcp"), TEXT("bEnableNotificationHandler"), bNotificationHandlerEnabled, GEngineIni);
	if (bNotificationHandlerEnabled)
	{
		OnlineNotificationHandler = MakeShared<FOnlineNotificationHandler, ESPMode::ThreadSafe>();

		bool bNotificationTransportManagerEnabled = false;
		GConfig->GetBool(TEXT("OnlineSubsystemMcp"), TEXT("bEnableNotificationTransportManager"), bNotificationTransportManagerEnabled, GEngineIni);
		if (bNotificationTransportManagerEnabled)
		{
			OnlineNotificationTransportManager = MakeShared<FOnlineNotificationTransportManager, ESPMode::ThreadSafe>();
		}
	}

	VoiceInterface = MakeShared<FOnlineVoiceImpl, ESPMode::ThreadSafe>(this);
	if (!VoiceInterface->Init()) VoiceInterface = nullptr;

	InitXmpp();

	OnLoginChangedHandle = McpIdentity->AddOnLoginChangedDelegate_Handle(FOnLoginChangedDelegate::CreateRaw(this, &FOnlineSubsystemMcp::OnLoginChanged));
	LastTickTime = FDateTime::UtcNow();
	return true;
}

IOnlineSessionPtr FOnlineSubsystemMcp::GetSessionInterface() const
{
	return McpSessions;
}

IOnlineFriendsPtr FOnlineSubsystemMcp::GetFriendsInterface() const
{
	return McpFriends;
}

IOnlineGroupsPtr FOnlineSubsystemMcp::GetGroupsInterface() const
{
	return McpGroups;
}

IOnlinePartyPtr FOnlineSubsystemMcp::GetPartyInterface() const
{
	return McpParty;
}

IOnlineSharedCloudPtr FOnlineSubsystemMcp::GetSharedCloudInterface() const
{
	return nullptr;
}

IOnlineUserCloudPtr FOnlineSubsystemMcp::GetUserCloudInterface() const
{
	return McpUserCloud;
}

IOnlineEntitlementsPtr FOnlineSubsystemMcp::GetEntitlementsInterface() const
{
	return McpEntitlements;
}

IOnlineLeaderboardsPtr FOnlineSubsystemMcp::GetLeaderboardsInterface() const
{
	return nullptr;
}

IOnlineVoicePtr FOnlineSubsystemMcp::GetVoiceInterface() const
{
	return VoiceInterface;
}

IOnlineExternalUIPtr FOnlineSubsystemMcp::GetExternalUIInterface() const
{
	return nullptr;
}

IOnlineIdentityPtr FOnlineSubsystemMcp::GetIdentityInterface() const
{
	return McpIdentity;
}

IOnlineTitleFilePtr FOnlineSubsystemMcp::GetTitleFileInterface() const
{
	return McpTitleFile;
}

IOnlineStorePtr FOnlineSubsystemMcp::GetStoreInterface() const
{
	return nullptr;
}

IOnlineStoreV2Ptr FOnlineSubsystemMcp::GetStoreV2Interface() const
{
	return McpStore;
}

IOnlinePurchasePtr FOnlineSubsystemMcp::GetPurchaseInterface() const
{
	return McpPurchase;
}

IOnlineEventsPtr FOnlineSubsystemMcp::GetEventsInterface() const
{
	return nullptr;
}

IOnlineAchievementsPtr FOnlineSubsystemMcp::GetAchievementsInterface() const
{
	return nullptr;
}

IOnlineSharingPtr FOnlineSubsystemMcp::GetSharingInterface() const
{
	return nullptr;
}

IOnlineUserPtr FOnlineSubsystemMcp::GetUserInterface() const
{
	return McpUsers;
}

IOnlineMessagePtr FOnlineSubsystemMcp::GetMessageInterface() const
{
	return McpMessages;
}

IOnlinePresencePtr FOnlineSubsystemMcp::GetPresenceInterface() const
{
	return McpPresence;
}

IOnlineChatPtr FOnlineSubsystemMcp::GetChatInterface() const
{
	return McpChat;
}

IOnlineTurnBasedPtr FOnlineSubsystemMcp::GetTurnBasedInterface() const
{
	return nullptr;
}

IOnlineTimePtr FOnlineSubsystemMcp::GetTimeInterface() const
{
	return McpTime;
}

FString FOnlineSubsystemMcp::GetAppId() const
{
	return McpGameService.IsValid() ? McpGameService->GetAppName() : TEXT("MissingGameServiceForAppId");
}

EOnlineEnvironment::Type FOnlineSubsystemMcp::GetOnlineEnvironment() const
{
	return McpGameService->GetBackendEnvironment() == TEXT("prod") ? EOnlineEnvironment::Production : EOnlineEnvironment::Development;
}

void FOnlineSubsystemMcp::PreUnload()
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineSubsystemMcp::PreUnload() Name: %s Dedicated: %s"), *GetInstanceName().ToString(), IsDedicated() ? TEXT("true") : TEXT("false"));

	if (McpIdentity.IsValid()) McpIdentity->PreUnload();
	if (McpFriends.IsValid()) McpFriends->PreUnload();
	if (McpConnectionStatusService.IsValid()) McpConnectionStatusService->StopConnectionPing();
	if (McpTitleFile.IsValid()) McpTitleFile->PreUnload();

	CleanupPendingRequests();
}

bool FOnlineSubsystemMcp::Shutdown()
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineSubsystemMcp::Shutdown() Name: %s Dedicated: %s"), *GetInstanceName().ToString(), IsDedicated() ? TEXT("true") : TEXT("false"));

	bIsInShutdown = true;
	FOnlineSubsystemImpl::Shutdown();

	if (OnlineAsyncTaskThread)
	{
		// Destroy the online async task thread
		delete OnlineAsyncTaskThread;
		OnlineAsyncTaskThread = nullptr;
	}

	if (OnlineAsyncTaskThreadRunnable)
	{
		delete OnlineAsyncTaskThreadRunnable;
		OnlineAsyncTaskThreadRunnable = nullptr;
	}

	if (VoiceInterface.IsValid()) VoiceInterface->Shutdown();

	if (McpIdentity.IsValid()) McpIdentity->ClearOnLoginChangedDelegate_Handle(OnLoginChangedHandle);

#define DESTRUCT_INTERFACE(Interface) \
	if (Interface.IsValid())		  \
	{								  \
		ensure(Interface.IsUnique()); \
		Interface = nullptr;		  \
	}

	McpServices.Empty();

	// Destruct the interfaces
	DESTRUCT_INTERFACE(McpIdentity);
	DESTRUCT_INTERFACE(McpTime);
	DESTRUCT_INTERFACE(McpSessions);
	DESTRUCT_INTERFACE(McpEntitlements);
	DESTRUCT_INTERFACE(McpBuildInfoServiceV2);
	DESTRUCT_INTERFACE(McpCatalogService);
	DESTRUCT_INTERFACE(McpPriceEngineService);
	DESTRUCT_INTERFACE(McpEulaService);
	DESTRUCT_INTERFACE(McpOrderService);
	DESTRUCT_INTERFACE(McpPaymentService);
	DESTRUCT_INTERFACE(McpStore);
	DESTRUCT_INTERFACE(McpPurchase);
	DESTRUCT_INTERFACE(McpAccountMapping);
	DESTRUCT_INTERFACE(McpGameService);
	DESTRUCT_INTERFACE(McpTitleFile);
	DESTRUCT_INTERFACE(McpFriends);
	DESTRUCT_INTERFACE(McpGroups);
	DESTRUCT_INTERFACE(McpParty);
	DESTRUCT_INTERFACE(McpUsers);
	DESTRUCT_INTERFACE(McpMessages);
	DESTRUCT_INTERFACE(McpPresence);
	DESTRUCT_INTERFACE(McpChat);
	DESTRUCT_INTERFACE(McpPersona);
	DESTRUCT_INTERFACE(McpImageService);
	DESTRUCT_INTERFACE(McpWaitingRoom);
	DESTRUCT_INTERFACE(McpCodeRedemption);
	DESTRUCT_INTERFACE(McpAccess);
	DESTRUCT_INTERFACE(McpGameAccess);
	DESTRUCT_INTERFACE(McpServiceAvailability);
	DESTRUCT_INTERFACE(VoiceInterface);

	if (ServiceMonitor.IsValid())
	{
		ServiceMonitor.Reset();
	}

	return true;
}

bool FOnlineSubsystemMcp::Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	if (FOnlineSubsystemImpl::Exec(InWorld, Cmd, Ar))
	{
		return true;
	}

	if (FParse::Command(&Cmd, TEXT("TEST"))) return false;
	if (FParse::Command(&Cmd, TEXT("XMPP"))) return HandleXmppExecCommands(InWorld, Cmd, Ar);
	if (FParse::Command(&Cmd, TEXT("HTTP"))) return HandleHttpExecCommands(InWorld, Cmd, Ar);
	return false;
}

bool FOnlineSubsystemMcp::HandleAccountExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return false;
}

bool FOnlineSubsystemMcp::HandleAuthExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return false;
}

bool FOnlineSubsystemMcp::HandleCodeExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return false;
}

bool FOnlineSubsystemMcp::HandleEULAExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return false;
}

bool FOnlineSubsystemMcp::HandleHttpExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return FHttpModule::Get().Exec(InWorld, *FString::Printf(TEXT("http %s"), Cmd), Ar);
}

bool FOnlineSubsystemMcp::HandleLightswitchExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return false;
}

bool FOnlineSubsystemMcp::HandlePartyExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return true;
}

bool FOnlineSubsystemMcp::HandleXmppExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar)
{
	return FXmppModule::Get().Exec(InWorld, *FString::Printf(TEXT("xmpp %s"), Cmd), Ar);
}

FGameServiceMcpPtr FOnlineSubsystemMcp::GetMcpGameService()
{
	return McpGameService;
}

FOnlineImageServiceMcpPtr FOnlineSubsystemMcp::GetMcpImageService()
{
	return McpImageService;
}

FOnlineWaitingRoomMcpPtr FOnlineSubsystemMcp::GetMcpWaitingRoomService()
{
	return McpWaitingRoom;
}

FOnlineCodeRedemptionServiceMcpPtr FOnlineSubsystemMcp::GetMcpCodeRedemptionService()
{
	return McpCodeRedemption;
}

FOnlineStompConnectionManagerMcpPtr FOnlineSubsystemMcp::GetMcpStompConnectionManagerService()
{
	return McpStompConnectionManager;
}

FOnlineIdentityMcpPtr FOnlineSubsystemMcp::GetMcpIdentityService()
{
	return McpIdentity;
}

FOnlinePersonaMcpPtr FOnlineSubsystemMcp::GetMcpPersonaService()
{
	return McpPersona;
}

FOnlineAccountMappingMcpPtr FOnlineSubsystemMcp::GetMcpAccountMappingService()
{
	return McpAccountMapping;
}

FOnlineEntitlementsMcpPtr FOnlineSubsystemMcp::GetMcpEntitlementsService()
{
	return McpEntitlements;
}

FOnlineBuildInfoServiceMcpV2Ptr FOnlineSubsystemMcp::GetMcpBuildInfoServiceV2Service()
{
	return McpBuildInfoServiceV2;
}

FOnlineCatalogServiceMcpPtr FOnlineSubsystemMcp::GetMcpCatalogServiceService()
{
	return McpCatalogService;
}

FOnlinePriceEngineServiceMcpPtr FOnlineSubsystemMcp::GetMcpPriceEngineServiceService()
{
	return McpPriceEngineService;
}

FOnlineEulaServiceMcpPtr FOnlineSubsystemMcp::GetMcpEulaServiceService()
{
	return McpEulaService;
}

FOnlineOrderServiceMcpPtr FOnlineSubsystemMcp::GetMcpOrderServiceService()
{
	return McpOrderService;
}

FOnlinePaymentServiceMcpPtr FOnlineSubsystemMcp::GetMcpPaymentServiceService()
{
	return McpPaymentService;
}

FOnlineStoreMcpPtr FOnlineSubsystemMcp::GetMcpStoreService()
{
	return McpStore;
}

FOnlinePurchaseMcpPtr FOnlineSubsystemMcp::GetMcpPurchaseService()
{
	return McpPurchase;
}

FOnlineConnectionStatusMcpPtr FOnlineSubsystemMcp::GetMcpConnectionStatusServiceService()
{
	return McpConnectionStatusService;
}

FOnlineServiceAvailabilityMcpPtr FOnlineSubsystemMcp::GetMcpServiceAvailabilityService()
{
	return McpServiceAvailability;
}

FOnlineGameAccessMcpPtr FOnlineSubsystemMcp::GetMcpGameAccessService()
{
	return McpGameAccess;
}

FOnlineAccessMcpPtr FOnlineSubsystemMcp::GetMcpAccessService()
{
	return McpAccess;
}

FOnlineTitleFileMcpPtr FOnlineSubsystemMcp::GetMcpTitleFileService()
{
	return McpTitleFile;
}

FOnlineUserCloudMcpPtr FOnlineSubsystemMcp::GetMcpUserCloudService()
{
	return McpUserCloud;
}

FOnlineSessionMcpPtr FOnlineSubsystemMcp::GetMcpSessionService()
{
	return McpSessions;
}

FOnlineFriendsMcpPtr FOnlineSubsystemMcp::GetMcpFriendsService()
{
	return McpFriends;
}

FOnlinePartySystemMcpPtr FOnlineSubsystemMcp::GetMcpPartyService()
{
	return McpParty;
}

FOnlineGroupsMcpPtr FOnlineSubsystemMcp::GetMcpGroupsService()
{
	return McpGroups;
}

FOnlineUsersMcpPtr FOnlineSubsystemMcp::GetMcpUsersService()
{
	return McpUsers;
}

FOnlineMessagesMcpPtr FOnlineSubsystemMcp::GetMcpMessagesService()
{
	return McpMessages;
}

FOnlinePresenceMcpPtr FOnlineSubsystemMcp::GetMcpPresenceService()
{
	return McpPresence;
}

FOnlineChatMcpPtr FOnlineSubsystemMcp::GetMcpChatService()
{
	return McpChat;
}

FOnlineContentControlsServiceMcpPtr FOnlineSubsystemMcp::GetMcpContentControlsService()
{
	return McpContentControlsService;
}

FOnlineTimeMcpPtr FOnlineSubsystemMcp::GetMcpTimeService()
{
	return McpTime;
}

TSharedRef<IStompClient> FOnlineSubsystemMcp::GetMcpStompClient(const FUniqueNetId& UserId)
{
	return McpStompConnectionManager->GetConnection(UserId);
}

bool FOnlineSubsystemMcp::Tick(float DeltaTime)
{
	QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineSubsystemMcp_Tick);

	const FDateTime CurrentTime = FDateTime::UtcNow();
	DeltaTime = (CurrentTime - LastTickTime).GetTotalSeconds();

	if (DeltaTime > 3.0) UE_LOG_ONLINE(Verbose, TEXT("Large tick time detected %0.4f"), DeltaTime);

	LastTickTime = CurrentTime;

	if (!FOnlineSubsystemImpl::Tick(DeltaTime))
	{
		return false;
	}

	HttpRetryManager->Update();
	FXmppModule::Get().ProcessPendingRemovals();
	if (OnlineAsyncTaskThreadRunnable) OnlineAsyncTaskThreadRunnable->GameTick();
	if (McpSessions.IsValid()) McpSessions->Tick(DeltaTime);
	if (McpIdentity.IsValid()) McpIdentity->Tick(DeltaTime);
	if (McpConnectionStatusService.IsValid()) McpConnectionStatusService->Tick(DeltaTime);
	if (McpServiceAvailability.IsValid()) McpServiceAvailability->Tick(DeltaTime);
	if (McpGameAccess.IsValid()) McpGameAccess->Tick(DeltaTime);
	if (McpAccess.IsValid()) McpAccess->Tick(DeltaTime);
	if (VoiceInterface.IsValid()) VoiceInterface->Tick(DeltaTime);
	if (McpParty.IsValid()) McpParty->Tick(DeltaTime);
	if (McpTitleFile.IsValid()) McpTitleFile->Tick(DeltaTime);
	if (McpWaitingRoom.IsValid()) McpWaitingRoom->Tick(DeltaTime);

	TickClientRequests(DeltaTime);
	TickUserRequests(DeltaTime);

	return true;
}

TSharedRef<FOnlineHttpRequest> FOnlineSubsystemMcp::CreateRequest(const FHttpRetrySystem::FRetryLimitCountSetting& RetryLimitCountOverride, const FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting& RetryTimeoutRelativeSecondsOverride, const FHttpRetrySystem::FRetryResponseCodes& RetryResponseCodes)
{
	check(HttpRetryManager.IsValid());
	return HttpRetryManager->CreateOnlineHttpRequest(RetryLimitCountOverride, RetryTimeoutRelativeSecondsOverride, RetryResponseCodes);
}

TSharedPtr<IXmppConnection> FOnlineSubsystemMcp::CreateXmppConnection(const FUniqueNetId& UserId, bool bReuseExisting)
{
	TSharedPtr<IXmppConnection> Connection = nullptr;
	if (!IsXmppEnabled()) return Connection;

	const FString UserIdStr = UserId.ToString();
	if (bReuseExisting)
	{
		Connection = FXmppModule::Get().GetConnection(UserIdStr);
		if (Connection.IsValid()) return Connection;
	}

	RemoveXmppConnection(UserId);
	Connection = FXmppModule::Get().CreateConnection(UserIdStr);
	ConfigureXmppConnection(Connection.ToSharedRef());

	for (const FBaseServiceMcpPtr& McpService : McpServices)
	{
		McpService->HandleXmppConnectionCreated(Connection.ToSharedRef());
	}

	return Connection;
}

void FOnlineSubsystemMcp::RemoveXmppConnection(const FUniqueNetId& UserId)
{
	if (!IsXmppEnabled()) return;

	const FString UserIdStr = UserId.ToString();
	TSharedPtr<IXmppConnection> Connection = FXmppModule::Get().GetConnection(UserIdStr);
	if (!Connection.IsValid()) return;

	for (const FBaseServiceMcpPtr& Service : McpServices)
	{
		Service->HandleXmppConnectionRemoved(Connection.ToSharedRef());
	}

	FXmppModule::Get().RemoveConnection(UserId.ToString());
}

TSharedPtr<IXmppConnection> FOnlineSubsystemMcp::GetXmppConnection(const FUniqueNetId& UserId) const
{
	if (IsXmppEnabled())
	{
		return FXmppModule::Get().GetConnection(UserId.ToString());
	}
	return nullptr;
}

FString FOnlineSubsystemMcp::FilterResponseStr(const FString& ResponseStr, const TArray<FString>& RedactFields /*= {}*/) const
{
#if !UE_BUILD_SHIPPING
	return ResponseStr;
#else
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(MoveTemp(ResponseStr));

	const FString RedactedText = TEXT("[REDACTED]");
	TSharedPtr<FJsonObject> Result;
	if (FJsonSerializer::Deserialize(Reader, Result))
	{
		for (const FString& Field : RedactFields)
		{
			if (Result->HasField(Field))
			{
				Result->SetStringField(Field, RedactedText);
			}
		}

		FString FilteredStr;
		const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&FilteredStr);
		if (FJsonSerializer::Serialize(Result.ToSharedRef(), Writer))
		{
			return FilteredStr;
		}
	}
	return ResponseStr;
#endif
}

FString FOnlineSubsystemMcp::GetClientId() const
{
	if (IsServer())
	{
		const FServicePermissionsMcp* ServerPerms = McpGameService->GetMcpConfiguration().GetServicePermissionsByName(FServicePermissionsMcp::DefaultServer);
		if (ServerPerms) return ServerPerms->Id;
	}

	const FServicePermissionsMcp* ClientPerms = McpGameService->GetMcpConfiguration().GetServicePermissionsByName(FServicePermissionsMcp::DefaultClient);
	if (ClientPerms) return ClientPerms->Id;

	return TEXT("");
}


TSharedPtr<const FUniqueNetId> FOnlineSubsystemMcp::GetFriendId(const FString& DisplayName) const
{
	TSharedPtr<FUniqueNetId> Result = nullptr;
	TArray<TSharedRef<FOnlineFriend>> FriendsList;
	McpFriends->GetFriendsList(0, TEXT(""), FriendsList);
	for (const TSharedRef<FOnlineFriend>& Friend : FriendsList)
	{
		TSharedPtr<FOnlineUser> OnlineUser = McpUsers->GetUserInfo(0, Friend->GetUserId().Get());
		if (OnlineUser.IsValid() && OnlineUser->GetDisplayName().Equals(DisplayName, ESearchCase::IgnoreCase))
		{
			return Friend->GetUserId();
		}
	}

	return nullptr;
}

bool FOnlineSubsystemMcp::ProcessRequest(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr)
{
	if (IsServer())
	{
		return ProcessRequestAsClient(McpService, GetClientId(), HttpRequest, OutErrorStr);
	}
	else
	{
		return ProcessRequestAsUser(McpService, UserId, HttpRequest, OutErrorStr);
	}
}

bool FOnlineSubsystemMcp::ProcessRequestAsClient(const FBaseServiceMcp& McpService, const FString& ClientId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr)
{
	UE_LOG_ONLINE(VeryVerbose, TEXT("Queuing MCP request for client=%s url=%s"), *ClientId, *HttpRequest->GetURL());

	HttpRequest->SetHeader(TEXT("User-Agent"), McpGameService->GetUserAgent());
	McpService.SetCommonRequestHeaders(HttpRequest);

	FScopeLock Lock(&ClientMcpRequestsLock);
	bRequestClientAuth = true;

	ClientMcpRequests.FindOrAdd(ClientId).Add(HttpRequest);
	return true;
}

bool FOnlineSubsystemMcp::ProcessRequestAsUser(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr)
{
	TSharedPtr<FUserOnlineAccountMcp> UserAuth = StaticCastSharedPtr<FUserOnlineAccountMcp>(McpIdentity->GetUserAccount(UserId));
	if (!UserAuth.IsValid())
	{
		const TSharedPtr<const FUniqueNetId> LocalUserID = McpIdentity->GetUniquePlayerId(0);
		if (LocalUserID.IsValid())
		{
			UserAuth = StaticCastSharedPtr<FUserOnlineAccountMcp>(McpIdentity->GetUserAccount(*LocalUserID));
		}
	}

	if (!UserAuth.IsValid())
	{
		OutErrorStr = FString::Printf(TEXT("Invalid user auth for id=%s. Need to login first"), *UserId.ToDebugString());
		HttpRequest->CancelRequest();
		return false;
	}

	if (UserAuth->AuthToken.AuthState == EAuthTokenState::AuthValid && UserAuth->AuthToken.AccessExpires <= 0.0)
	{
		McpIdentity->RefreshAuth(UserAuth->AuthToken);
	}

	UE_LOG_ONLINE(VeryVerbose, TEXT("Queuing MCP request for user=%s url=%s"), *UserId.ToDebugString(), *HttpRequest->GetURL());

	HttpRequest->SetHeader(TEXT("User-Agent"), McpGameService->GetUserAgent());
	McpService.SetCommonRequestHeaders(HttpRequest);

	FScopeLock Lock(&UserMcpRequestsLock);

	UserMcpRequests.FindOrAdd(UserAuth->GetUserId()->ToString()).Add(HttpRequest);
	return true;
}

bool FOnlineSubsystemMcp::ProcessUserPurchaseRequest(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr)
{
	FString AuthStr;
	if (!McpService.GetUserPurchaseAuth(UserId, AuthStr))
	{
		OutErrorStr = FString::Printf(TEXT("Invalid user purchase auth for id=%s. Need to login first"), *UserId.ToDebugString());
		HttpRequest->CancelRequest();
		return false;
	}

	UE_LOG_ONLINE(VeryVerbose, TEXT("Queuing MCP purchase request for user=%s url=%s"), *UserId.ToDebugString(), *HttpRequest->GetURL());
	HttpRequest->SetHeader(TEXT("User-Agent"), McpGameService->GetUserAgent());
	HttpRequest->SetHeader(TEXT("Authorization"), AuthStr);
	McpService.SetCommonRequestHeaders(HttpRequest);

	return HttpRequest->ProcessRequest();
}

void FOnlineSubsystemMcp::QueueAsyncTask(FOnlineAsyncTask* AsyncTask) const
{
	check(OnlineAsyncTaskThreadRunnable);
	OnlineAsyncTaskThreadRunnable->AddToInQueue(AsyncTask);
}

FOnlineSubsystemMcp::FHttpServiceTrackerFactoryDelegate& FOnlineSubsystemMcp::GetHttpServiceTrackerFactory()
{
	static FHttpServiceTrackerFactoryDelegate Delegate;
	return Delegate;
}

FOnlineSubsystemMcp::FXmppConfigurationDelegate& FOnlineSubsystemMcp::GetXmppConfigurationDelegate()
{
	static FXmppConfigurationDelegate Delegate;
	return Delegate;
}

bool FOnlineSubsystemMcp::IsXmppEnabled() const
{
	return bXmppEnabled && FXmppModule::IsAvailable();
}

void FOnlineSubsystemMcp::ServiceStatusUpdated(const FBaseServiceMcp& McpService, EOnlineServerConnectionStatus::Type InConnectionStatus)
{
	EOnlineServerConnectionStatus::Type PreviousStatus = ConnectionStatus;
	if (InConnectionStatus != PreviousStatus)
	{
		ConnectionStatus = InConnectionStatus;
		UE_LOG_ONLINE(Log, TEXT("Service status updated [%s] -> [%s]"), EOnlineServerConnectionStatus::ToString(PreviousStatus), EOnlineServerConnectionStatus::ToString(ConnectionStatus));
		TriggerOnConnectionStatusChangedDelegates(PreviousStatus, ConnectionStatus);
	}
}

void FOnlineSubsystemMcp::ForceHttpFailRate(const float Factor) const
{
	if (Factor < 0 || Factor > 1)
	{
		UE_LOG_ONLINE(Warning, TEXT("Ignoring invalid value of HttpRetryForceFailRate %f"), Factor);
		return;
	}

	UE_LOG_ONLINE(Warning, TEXT("Setting HttpRetryForceFailRate to %f."), Factor);
	check(HttpRetryManager.IsValid());

	HttpRetryManager->SetRandomFailureRate(Factor);
}

void FOnlineSubsystemMcp::SetupServiceTracking()
{
	const FHttpServiceTrackerFactoryDelegate& FactoryDelegate = GetHttpServiceTrackerFactory();
	if (FactoryDelegate.IsBound())
	{
		ServiceMonitor = FactoryDelegate.Execute();
		return;
	}

	bool bEnableDefaultServiceTracker = false;
	GConfig->GetBool(TEXT("OnlineSubsystemMcp"), TEXT("bEnableDefaultServiceTracker"), bEnableDefaultServiceTracker, GEngineIni);
	if (!bEnableDefaultServiceTracker)
	{
		return;
	}

	const EAnalyticsBuildType AnalyticsBuildType = GetAnalyticsBuildType();
	if (AnalyticsBuildType != EAnalyticsBuildType::Development || AnalyticsBuildType != EAnalyticsBuildType::Release) // Allow only Dev and Release
	{
		return;
	}

	bEnableDefaultServiceTracker = true;

	float TrackingInterval = FTimespan::FromMinutes(15).GetTotalSeconds();
	GConfig->GetFloat(TEXT("OnlineSubsystemMcp"), TEXT("McpServiceTrackingInterval"), TrackingInterval, GEngineIni);

	FString TrackingURL = TEXT("https://metric-public-service-prod.ol.epicgames.com/");
	GConfig->GetString(TEXT("OnlineSubsystemMcp"), TEXT("McpServiceTrackingURL"), TrackingURL, GEngineIni);

	FHttpServiceTrackerConfig Config;
	Config.APIKey = FString::Printf(TEXT("%s.%s.%s.%s"), TEXT("McpServiceTracker"), GInternalGameName, *FString(FPlatformProperties::IniPlatformName()), AnalyticsBuildType == EAnalyticsBuildType::Release ? TEXT("Release") : TEXT("Dev"));
	Config.APIServer = TrackingURL;
	Config.ApiVersion = TEXT("");
	Config.AggregationInterval = FTimespan::FromSeconds(TrackingInterval);

	ServiceMonitor = MakeShared<FHttpServiceTracker>(Config);
}

void FOnlineSubsystemMcp::InitService(const FBaseServiceMcpPtr& Service)
{
	McpServices.Add(Service);
	Service->Init();
}

void FOnlineSubsystemMcp::InitXmpp()
{
	const FString ConfigSection = TEXT("OnlineSubsystemMcp");
	const FString ConfigSectionInstance = FString::Printf(TEXT("OnlineSubsystemMcp %s"), *GetInstanceName().ToString());

	GConfig->GetBool(*ConfigSection, TEXT("bEnableXmpp"), bXmppEnabled, GEngineIni);
	GConfig->GetBool(*ConfigSectionInstance, TEXT("bEnableXmpp"), bXmppEnabled, GEngineIni);

	if (bXmppEnabled)
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("NOMCPXMPP")))
		{
			bXmppEnabled = false;
			return;
		}

		GConfig->GetBool(TEXT("OnlineSubsystemMcp"), TEXT("bEnableNotificationTransportXmpp"), bNotificationTransportXmppEnabled, GEngineIni);
		const FOnlineNotificationTransportManagerPtr TransportManager = GetOnlineNotificationTransportManager();
		if (bNotificationTransportXmppEnabled && TransportManager.IsValid())
		{
			TransportManager->AddNotificationTransport(MakeShared<FOnlineNotificationTransportXmpp, ESPMode::ThreadSafe>(this));
		}
	}
	else
	{
		bXmppEnabled = false;
	}
}

void FOnlineSubsystemMcp::OnLoginChanged(int LocalUserNum)
{
	if (McpIdentity.IsValid())
	{
		TSharedPtr<const FUniqueNetId> UserId = McpIdentity->GetUniquePlayerId(LocalUserNum);
		if (UserId.IsValid())
		{
			const ELoginStatus::Type LoginState = McpIdentity->GetLoginStatus(LocalUserNum);
			for (const FBaseServiceMcpPtr Service : McpServices)
			{
				Service->HandleLoginChanged(*UserId, LoginState);
			}
		}
	}
}

void FOnlineSubsystemMcp::CleanupPendingRequests()
{
	{
		FScopeLock Lock(&UserMcpRequestsLock);
		for (auto& UserRequests : UserMcpRequests)
		{
			for (const TSharedRef<IHttpRequest>& HttpRequest : UserRequests.Value)
			{
				UE_LOG_ONLINE(VeryVerbose, TEXT("Cancelling MCP request for user=%s url=%s"), *UserRequests.Key, *HttpRequest->GetURL());
				HttpRequest->CancelRequest();
			}
		}
		UserMcpRequests.Empty();
	}

	{
		FScopeLock Lock(&ClientMcpRequestsLock);
		for (auto& ClientRequests : UserMcpRequests)
		{
			for (const TSharedRef<IHttpRequest>& HttpRequest : ClientRequests.Value)
			{
				UE_LOG_ONLINE(VeryVerbose, TEXT("Cancelling MCP request for client=%s url=%s"), *ClientRequests.Key, *HttpRequest->GetURL());
				HttpRequest->CancelRequest();
			}
		}
		ClientMcpRequests.Empty();
	}
}

void FOnlineSubsystemMcp::ConfigureXmppConnection(const TSharedRef<IXmppConnection>& XmppConnection) const
{
	FXmppServer XmppServerConfig(XmppConnection.Get().GetServer());
	FString ConfigOverride;

	FParse::Value(FCommandLine::Get(), TEXT("EPICAPP="), ConfigOverride);
	if (ConfigOverride.IsEmpty()) FParse::Value(FCommandLine::Get(), TEXT("EPICENV="), ConfigOverride);
	if (ConfigOverride.IsEmpty()) FParse::Value(FCommandLine::Get(), TEXT("MCPCONFIG="), ConfigOverride);

	GetXmppConfigurationDelegate().ExecuteIfBound(ConfigOverride, XmppServerConfig);

	const FString ConfigSection = TEXT("OnlineSubsystemMcp.XMPP");
	for (int i = 0; i < 2; ++i)
	{
		FString IniSection = i == 0 ? ConfigSection : ConfigSection + TEXT(" ") + ConfigOverride;
		GConfig->GetBool(*IniSection, TEXT("bUseSSL"), XmppServerConfig.bUseSSL, GEngineIni);
		GConfig->GetString(*IniSection, TEXT("ServerAddr"), XmppServerConfig.ServerAddr, GEngineIni);
		GConfig->GetInt(*IniSection, TEXT("ServerPort"), XmppServerConfig.ServerPort, GEngineIni);
		GConfig->GetString(*IniSection, TEXT("Domain"), XmppServerConfig.Domain, GEngineIni);
		if (GConfig->GetFloat(*IniSection, TEXT("PingInterval"), XmppServerConfig.PingInterval, GEngineIni) && XmppServerConfig.PingInterval <= 1.0f) XmppServerConfig.PingInterval = 1.0f;
		if (GConfig->GetFloat(*IniSection, TEXT("PingTimeout"), XmppServerConfig.PingTimeout, GEngineIni) && XmppServerConfig.PingTimeout <= 1.0f) XmppServerConfig.PingTimeout = 1.0f;
		GConfig->GetBool(*IniSection, TEXT("bPrivateChatFriendsOnly"), XmppServerConfig.bPrivateChatFriendsOnly, GEngineIni);

		if (XmppServerConfig.PingTimeout > XmppServerConfig.PingInterval) XmppServerConfig.PingTimeout = XmppServerConfig.PingInterval;
	}

	XmppServerConfig.AppId = GetAppId();
	XmppConnection.Get().SetServer(XmppServerConfig);
}

void FOnlineSubsystemMcp::TickClientRequests(float DeltaTime)
{
	if (!McpIdentity.IsValid()) return;

	FScopeLock Lock(&ClientMcpRequestsLock);

	TArray<FString> ClientsToAuth;
	for (const TPair<FString, TArray<TSharedRef<IHttpRequest>>>& ClientRequests : ClientMcpRequests)
	{
		FString ClientId = ClientRequests.Key;
		const TSharedPtr<FClientOnlineAuth>& ClientAuth = McpIdentity->GetClientAuthTokenMcp(ClientId);
		if (!ClientAuth.IsValid() || (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthFailed && bRequestClientAuth) || ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthNotStarted)
		{
			bRequestClientAuth = false;
			ClientsToAuth.Add(ClientId);
		}
		else if (!ClientsToAuth.Contains(ClientId))
		{
			check(ClientAuth.IsValid());

			if (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthFailed)
			{
				while (ClientMcpRequests[ClientId].Num() > 0)
				{
					const TSharedRef<IHttpRequest> HttpRequest = ClientMcpRequests[ClientId].Pop();
					UE_LOG_ONLINE(VeryVerbose, TEXT("Cancelling MCP request for client=%s url=%s"), *ClientId, *HttpRequest->GetURL());
					HttpRequest->CancelRequest();
				}
			}
			else if (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthValid) // || AuthVerify_INprogress
			{
				while (ClientMcpRequests[ClientId].Num() > 0)
				{
					const TSharedRef<IHttpRequest> HttpRequest = ClientMcpRequests[ClientId].Pop();
					UE_LOG_ONLINE(VeryVerbose, TEXT("Running MCP request for client=%s url=%s"), *ClientId, *HttpRequest->GetURL());
					FString AuthStr;
					McpGameService->GetClientAuth(ClientId, AuthStr);
					HttpRequest->SetHeader(TEXT("Authorization"), AuthStr);
					HttpRequest->ProcessRequest();
				}
			}
		}
	}

	for (const FString& ClientId : ClientsToAuth)
	{
		McpIdentity->AuthClient(ClientId);
	}
}

void FOnlineSubsystemMcp::TickUserRequests(float DeltaTime)
{
	if (!McpIdentity.IsValid()) return;

	FScopeLock Lock(&UserMcpRequestsLock);

	for (const TPair<FString, TArray<TSharedRef<IHttpRequest>>>& UserRequests : UserMcpRequests)
	{
		FString UserId = UserRequests.Key;
		TSharedPtr<FUserOnlineAccount> UserAccount = McpIdentity->GetUserAccount(FUniqueNetIdString(UserRequests.Key));
		if (!UserAccount.IsValid())
		{
			while (UserMcpRequests[UserId].Num() > 0)
			{
				const TSharedRef<IHttpRequest> HttpRequest = UserMcpRequests[UserId].Pop();
				UE_LOG_ONLINE(VeryVerbose, TEXT("Cancelling MCP request for user=%s url=%s"), *UserId, *HttpRequest->GetURL());
				HttpRequest->CancelRequest();
			}
		}
		else
		{
			while (UserMcpRequests[UserId].Num() > 0)
			{
				const TSharedRef<IHttpRequest> HttpRequest = UserMcpRequests[UserId].Pop();
				UE_LOG_ONLINE(VeryVerbose, TEXT("Running MCP request for user=%s url=%s"), *UserId, *HttpRequest->GetURL());
				FString AuthStr;
				McpGameService->GetUserAuth(FUniqueNetIdString(UserId), AuthStr);
				HttpRequest->SetHeader(TEXT("Authorization"), AuthStr);
				HttpRequest->ProcessRequest();
			}
		}
	}
}

void FOnlineSubsystemMcp::TrackRequest(const FHttpRequestPtr& Request, FName EndpointName) const
{
	if (ServiceMonitor.IsValid()) ServiceMonitor->TrackRequest(Request, EndpointName);
}

void FOnlineSubsystemMcp::UpdateServiceConfig()
{
	for (const FBaseServiceMcpPtr& Service : McpServices)
	{
		Service->UpdateServiceConfig();
	}
}
