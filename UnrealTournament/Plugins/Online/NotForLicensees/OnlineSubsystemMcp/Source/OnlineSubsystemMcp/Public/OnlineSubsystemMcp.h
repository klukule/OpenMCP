#pragma once

#include "HttpRetrySystem.h"
#include "HttpServiceTracker.h"
#include "IStompClient.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemImpl.h"
#include "VoiceInterfaceImpl.h"
#include "OnlineAsyncTaskManagerMcp.h"
#include "OnlineSessionInterfaceMcp.h"
#include "XmppConnection.h"

/** Forward declarations of all interface classes */
typedef TSharedPtr<class FBaseServiceMcp, ESPMode::ThreadSafe> FBaseServiceMcpPtr;
typedef TSharedPtr<class FGameServiceMcp, ESPMode::ThreadSafe> FGameServiceMcpPtr;
typedef TSharedPtr<class FOnlineImageServiceMcp, ESPMode::ThreadSafe> FOnlineImageServiceMcpPtr;
typedef TSharedPtr<class FMessageSanitizerMcp, ESPMode::ThreadSafe> FMessageSanitizerMcpPtr;
typedef TSharedPtr<class FOnlineAccessMcp, ESPMode::ThreadSafe> FOnlineAccessMcpPtr;
typedef TSharedPtr<class FOnlineAccountMappingMcp, ESPMode::ThreadSafe> FOnlineAccountMappingMcpPtr;
typedef TSharedPtr<class FOnlineBuildInfoServiceMcpV2, ESPMode::ThreadSafe> FOnlineBuildInfoServiceMcpV2Ptr;
typedef TSharedPtr<class FOnlineCatalogServiceMcp, ESPMode::ThreadSafe> FOnlineCatalogServiceMcpPtr;
typedef TSharedPtr<class FOnlineChatMcp, ESPMode::ThreadSafe> FOnlineChatMcpPtr;
typedef TSharedPtr<class FOnlineCodeRedemptionServiceMcp, ESPMode::ThreadSafe> FOnlineCodeRedemptionServiceMcpPtr;
typedef TSharedPtr<class FOnlineConnectionStatusMcp, ESPMode::ThreadSafe> FOnlineConnectionStatusMcpPtr;
typedef TSharedPtr<class FOnlineEntitlementsMcp, ESPMode::ThreadSafe> FOnlineEntitlementsMcpPtr;
typedef TSharedPtr<class FOnlineEulaServiceMcp, ESPMode::ThreadSafe> FOnlineEulaServiceMcpPtr;
typedef TSharedPtr<class FOnlineFriendsMcp, ESPMode::ThreadSafe> FOnlineFriendsMcpPtr;
typedef TSharedPtr<class FOnlineGameAccessMcp, ESPMode::ThreadSafe> FOnlineGameAccessMcpPtr;
typedef TSharedPtr<class FOnlineGroupsMcp, ESPMode::ThreadSafe> FOnlineGroupsMcpPtr;
typedef TSharedPtr<class FOnlineIdentityMcp, ESPMode::ThreadSafe> FOnlineIdentityMcpPtr;
typedef TSharedPtr<class FOnlineMessagesMcp, ESPMode::ThreadSafe> FOnlineMessagesMcpPtr;
typedef TSharedPtr<class FOnlineOrderServiceMcp, ESPMode::ThreadSafe> FOnlineOrderServiceMcpPtr;
typedef TSharedPtr<class FOnlinePartySystemMcp, ESPMode::ThreadSafe> FOnlinePartySystemMcpPtr;
typedef TSharedPtr<class FOnlinePaymentServiceMcp, ESPMode::ThreadSafe> FOnlinePaymentServiceMcpPtr;
typedef TSharedPtr<class FOnlinePersonaMcp, ESPMode::ThreadSafe> FOnlinePersonaMcpPtr;
typedef TSharedPtr<class FOnlinePresenceMcp, ESPMode::ThreadSafe> FOnlinePresenceMcpPtr;
typedef TSharedPtr<class FOnlinePriceEngineServiceMcp, ESPMode::ThreadSafe> FOnlinePriceEngineServiceMcpPtr;
typedef TSharedPtr<class FOnlinePurchaseMcp, ESPMode::ThreadSafe> FOnlinePurchaseMcpPtr;
typedef TSharedPtr<class FOnlineServiceAvailabilityMcp, ESPMode::ThreadSafe> FOnlineServiceAvailabilityMcpPtr;
typedef TSharedPtr<class FOnlineStompConnectionManagerMcp, ESPMode::ThreadSafe> FOnlineStompConnectionManagerMcpPtr;
typedef TSharedPtr<class FOnlineStoreMcp, ESPMode::ThreadSafe> FOnlineStoreMcpPtr;
typedef TSharedPtr<class FOnlineTimeMcp, ESPMode::ThreadSafe> FOnlineTimeMcpPtr;
typedef TSharedPtr<class FOnlineTitleFileMcp, ESPMode::ThreadSafe> FOnlineTitleFileMcpPtr;
typedef TSharedPtr<class FOnlineUserCloudMcp, ESPMode::ThreadSafe> FOnlineUserCloudMcpPtr;
typedef TSharedPtr<class FOnlineUsersMcp, ESPMode::ThreadSafe> FOnlineUsersMcpPtr;
typedef TSharedPtr<class FOnlineWaitingRoomMcp, ESPMode::ThreadSafe> FOnlineWaitingRoomMcpPtr;
typedef TSharedPtr<class FOnlineContentControlsServiceMcp, ESPMode::ThreadSafe> FOnlineContentControlsServiceMcpPtr;

/**
*	OnlineSubsystemMcp - Implementation of the online subsystem for MCP services
*/
class ONLINESUBSYSTEMMCP_API FOnlineSubsystemMcp : public FOnlineSubsystemImpl
{
public:
	typedef TMap<FString, TArray<TSharedRef<IHttpRequest>>> FMcpRequestMap;

	// IOnlineSubsystem

	virtual IOnlineSessionPtr GetSessionInterface() const override;
	virtual IOnlineFriendsPtr GetFriendsInterface() const override;
	virtual IOnlineGroupsPtr GetGroupsInterface() const override;
	virtual IOnlinePartyPtr GetPartyInterface() const override;
	virtual IOnlineSharedCloudPtr GetSharedCloudInterface() const override;
	virtual IOnlineUserCloudPtr GetUserCloudInterface() const override;
	virtual IOnlineEntitlementsPtr GetEntitlementsInterface() const override;
	virtual IOnlineLeaderboardsPtr GetLeaderboardsInterface() const override;
	virtual IOnlineVoicePtr GetVoiceInterface() const override;
	virtual IOnlineExternalUIPtr GetExternalUIInterface() const override;
	virtual IOnlineIdentityPtr GetIdentityInterface() const override;
	virtual IOnlineTitleFilePtr GetTitleFileInterface() const override;
	virtual IOnlineStorePtr GetStoreInterface() const override;
	virtual IOnlineStoreV2Ptr GetStoreV2Interface() const override;
	virtual IOnlinePurchasePtr GetPurchaseInterface() const override;
	virtual IOnlineEventsPtr GetEventsInterface() const override;
	virtual IOnlineAchievementsPtr GetAchievementsInterface() const override;
	virtual IOnlineSharingPtr GetSharingInterface() const override;
	virtual IOnlineUserPtr GetUserInterface() const override;
	virtual IOnlineMessagePtr GetMessageInterface() const override;
	virtual IOnlinePresencePtr GetPresenceInterface() const override;
	virtual IOnlineChatPtr GetChatInterface() const override;
	virtual IOnlineTurnBasedPtr GetTurnBasedInterface() const override;
	virtual IOnlineTimePtr GetTimeInterface() const override;

	virtual bool Init() override;
	virtual void PreUnload() override;
	virtual bool Shutdown() override;
	virtual FString GetAppId() const override;
	virtual bool Exec(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar) override;
	virtual EOnlineEnvironment::Type GetOnlineEnvironment() const override;

	// FTickerObjectBase

	virtual bool Tick(float DeltaTime) override;

	// FOnlineSubsystemMcp

	/**
	* Is the MCP API enabled
	* @return true if MCP functionality is enabled, false otherwise
	*/
	static bool IsEnabled();

	/**
	 * Gets default client id for this app
	 * @return Client id or empty string if not found
	 */
	FString GetClientId() const;

	FOnlineTimeMcpPtr GetMcpTimeService();
	FOnlineIdentityMcpPtr GetMcpIdentityService();
	FOnlineUserCloudMcpPtr GetMcpUserCloudService();
	FOnlineSessionMcpPtr GetMcpSessionService();
	FOnlineAccountMappingMcpPtr GetMcpAccountMappingService();
	FOnlineEntitlementsMcpPtr GetMcpEntitlementsService();
	FOnlineBuildInfoServiceMcpV2Ptr GetMcpBuildInfoServiceV2Service();
	FOnlineCatalogServiceMcpPtr GetMcpCatalogServiceService();
	FOnlinePriceEngineServiceMcpPtr GetMcpPriceEngineServiceService();
	FOnlineEulaServiceMcpPtr GetMcpEulaServiceService();
	FOnlineOrderServiceMcpPtr GetMcpOrderServiceService();
	FOnlinePaymentServiceMcpPtr GetMcpPaymentServiceService();
	FOnlineStoreMcpPtr GetMcpStoreService();
	FOnlinePurchaseMcpPtr GetMcpPurchaseService();
	FOnlineConnectionStatusMcpPtr GetMcpConnectionStatusServiceService();
	FOnlineServiceAvailabilityMcpPtr GetMcpServiceAvailabilityService();
	FOnlineGameAccessMcpPtr GetMcpGameAccessService();
	FOnlineAccessMcpPtr GetMcpAccessService();
	FOnlineTitleFileMcpPtr GetMcpTitleFileService();
	FOnlineFriendsMcpPtr GetMcpFriendsService();
	FOnlinePartySystemMcpPtr GetMcpPartyService();
	FOnlineGroupsMcpPtr GetMcpGroupsService();
	FOnlineUsersMcpPtr GetMcpUsersService();
	FOnlineMessagesMcpPtr GetMcpMessagesService();
	FOnlinePresenceMcpPtr GetMcpPresenceService();
	FOnlineChatMcpPtr GetMcpChatService();
	FOnlinePersonaMcpPtr GetMcpPersonaService();
	FGameServiceMcpPtr GetMcpGameService();
	FOnlineImageServiceMcpPtr GetMcpImageService();
	FOnlineWaitingRoomMcpPtr GetMcpWaitingRoomService();
	FOnlineCodeRedemptionServiceMcpPtr GetMcpCodeRedemptionService();
	FOnlineStompConnectionManagerMcpPtr GetMcpStompConnectionManagerService();
	FOnlineContentControlsServiceMcpPtr GetMcpContentControlsService();

	TSharedRef<IStompClient> GetMcpStompClient(const FUniqueNetId& UserId);

PACKAGE_SCOPE:
	/** Only the factory makes instances */
	FOnlineSubsystemMcp() = delete;
	explicit FOnlineSubsystemMcp(FName InInstanceName);
	virtual ~FOnlineSubsystemMcp() override {}

	bool HandleAccountExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleAuthExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleCodeExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleEULAExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	// bool HandleFriendExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);// Moved to FOnlineSubsystemImpl
	bool HandleHttpExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandleLightswitchExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	bool HandlePartyExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);
	// bool HandleSessionExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar); // Moved to FOnlineSubsystemImpl
	bool HandleXmppExecCommands(UWorld* InWorld, const TCHAR* Cmd, FOutputDevice& Ar);


	TSharedRef<FOnlineHttpRequest> CreateRequest(
		const FHttpRetrySystem::FRetryLimitCountSetting& RetryLimitCountOverride = FHttpRetrySystem::FRetryLimitCountSetting::Unused(),
		const FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting& RetryTimeoutRelativeSecondsOverride = FHttpRetrySystem::FRetryTimeoutRelativeSecondsSetting::Unused(),
		const FHttpRetrySystem::FRetryResponseCodes& RetryResponseCodes = FHttpRetrySystem::FRetryResponseCodes()
	);
	void TrackRequest(const FHttpRequestPtr& Request, FName EndpointName) const;

	bool IsXmppEnabled() const;
	bool IsNotificationTransportXmppEnabled() const { return bNotificationTransportXmppEnabled; }
	TSharedPtr<IXmppConnection> GetXmppConnection(const FUniqueNetId& UserId) const;
	TSharedPtr<IXmppConnection> CreateXmppConnection(const FUniqueNetId& UserId, bool bReuseExisting = false);
	void RemoveXmppConnection(const FUniqueNetId& UserId);

	FString FilterResponseStr(const FString& ResponseStr, const TArray<FString>& RedactFields = {}) const;
	TSharedPtr<const FUniqueNetId> GetFriendId(const FString& DisplayName) const;

	bool ProcessRequest(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr);
	bool ProcessRequestAsClient(const FBaseServiceMcp& McpService, const FString& ClientId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr);
	bool ProcessRequestAsUser(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr);
	bool ProcessUserPurchaseRequest(const FBaseServiceMcp& McpService, const FUniqueNetId& UserId, const TSharedRef<IHttpRequest>& HttpRequest, FString& OutErrorStr);

	void QueueAsyncTask(FOnlineAsyncTask* AsyncTask) const;

	FUNC_DECLARE_DELEGATE(FHttpServiceTrackerFactoryDelegate, TSharedPtr<FHttpServiceTracker>);
	static FHttpServiceTrackerFactoryDelegate& GetHttpServiceTrackerFactory();

	DECLARE_DELEGATE_TwoParams(FXmppConfigurationDelegate, const FString& /*ConfigOverride*/, FXmppServer& /*XmppServerConfig*/);
	static FXmppConfigurationDelegate& GetXmppConfigurationDelegate();

	void ServiceStatusUpdated(const FBaseServiceMcp& McpService, EOnlineServerConnectionStatus::Type InConnectionStatus);

	virtual void UpdateServiceConfig();

	bool UseServerPermissions() const { return IsServer(); }

private:
	void ForceHttpFailRate(float Factor) const;
	void SetupServiceTracking();
	void InitService(const FBaseServiceMcpPtr& Service);
	void InitXmpp();
	void OnLoginChanged(int LocalUserNum);
	void CleanupPendingRequests();
	void ConfigureXmppConnection(const TSharedRef<IXmppConnection>& XmppConnection) const;

	void TickClientRequests(float DeltaTime);
	void TickUserRequests(float DeltaTime);

private:
	FOnlineTimeMcpPtr McpTime;
	FOnlineIdentityMcpPtr McpIdentity;
	FOnlineUserCloudMcpPtr McpUserCloud;
	FOnlineSessionMcpPtr McpSessions;
	FOnlineAccountMappingMcpPtr McpAccountMapping;
	FOnlineEntitlementsMcpPtr McpEntitlements;
	FOnlineBuildInfoServiceMcpV2Ptr McpBuildInfoServiceV2;
	FOnlineCatalogServiceMcpPtr McpCatalogService;
	FOnlinePriceEngineServiceMcpPtr McpPriceEngineService;
	FOnlineEulaServiceMcpPtr McpEulaService;
	FOnlineOrderServiceMcpPtr McpOrderService;
	FOnlinePaymentServiceMcpPtr McpPaymentService;
	FOnlineStoreMcpPtr McpStore;
	FOnlinePurchaseMcpPtr McpPurchase;
	FOnlineConnectionStatusMcpPtr McpConnectionStatusService;
	FOnlineServiceAvailabilityMcpPtr McpServiceAvailability;
	FOnlineGameAccessMcpPtr McpGameAccess;
	FOnlineAccessMcpPtr McpAccess;
	FOnlineTitleFileMcpPtr McpTitleFile;
	FOnlineFriendsMcpPtr McpFriends;
	FMessageSanitizerMcpPtr McpMessageSanitizer;
	FOnlinePartySystemMcpPtr McpParty;
	FOnlineGroupsMcpPtr McpGroups;
	FOnlineUsersMcpPtr McpUsers;
	FOnlineMessagesMcpPtr McpMessages;
	FOnlinePresenceMcpPtr McpPresence;
	FOnlineChatMcpPtr McpChat;
	FOnlinePersonaMcpPtr McpPersona;
	FOnlineVoiceImplPtr VoiceInterface;
	FGameServiceMcpPtr McpGameService;
	FOnlineImageServiceMcpPtr McpImageService;
	FOnlineWaitingRoomMcpPtr McpWaitingRoom;
	FOnlineCodeRedemptionServiceMcpPtr McpCodeRedemption;
	FOnlineStompConnectionManagerMcpPtr McpStompConnectionManager;
	FOnlineContentControlsServiceMcpPtr McpContentControlsService;

	TArray<FBaseServiceMcpPtr> McpServices;

	FOnlineAsyncTaskManagerMcp* OnlineAsyncTaskThreadRunnable;
	FRunnableThread* OnlineAsyncTaskThread;

	FMcpRequestMap UserMcpRequests;
	FCriticalSection UserMcpRequestsLock;

	FMcpRequestMap ClientMcpRequests;
	FCriticalSection ClientMcpRequestsLock;

	bool bXmppEnabled;
	bool bNotificationTransportXmppEnabled;

	EOnlineServerConnectionStatus::Type ConnectionStatus;

	TSharedPtr<FHttpServiceTracker> ServiceMonitor;
	TSharedPtr<FOnlineRetryManager> HttpRetryManager;

	FDelegateHandle OnLoginChangedHandle;

	FDateTime LastTickTime;

	TMap<FString, TSharedRef<IStompClient>> StompClientConnections;

	bool bIsInShutdown;
	bool bRequestClientAuth;
};

typedef TSharedPtr<FOnlineSubsystemMcp, ESPMode::ThreadSafe> FOnlineSubsystemMcpPtr;
