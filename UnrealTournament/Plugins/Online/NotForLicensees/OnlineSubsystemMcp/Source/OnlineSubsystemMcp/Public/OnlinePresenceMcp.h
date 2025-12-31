#pragma once

#include "BaseServiceMcp.h"
#include "OnlinePresenceInterface.h"
#include "XmppPresence.h"

class FOnlineUserPresenceMcp : public FOnlineUserPresence
{
public:
	FXmppUserPresence XmppPresence;

	void Update(const FXmppUserPresence& InXmppPresence, const FOnlineSubsystemMcp* McpSubsystem);
	void UpdateOnlineState(EXmppLoginStatus::Type NewOnlineState);
};

typedef TMap<FString, TSharedRef<FOnlineUserPresenceMcp>> FUserPresenceMcpMap;

class FOnlinePresenceMcp : public IOnlinePresence, public FBaseServiceMcp, public TSharedFromThis<FOnlinePresenceMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlinePresenceMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlinePresenceMcp() override {}

	virtual void SetPresence(const FUniqueNetId& User, const FOnlineUserPresenceStatus& Status, const FOnPresenceTaskCompleteDelegate& Delegate = FOnPresenceTaskCompleteDelegate()) override;
	virtual void QueryPresence(const FUniqueNetId& User, const FOnPresenceTaskCompleteDelegate& Delegate = FOnPresenceTaskCompleteDelegate()) override;
	virtual EOnlineCachedResult::Type GetCachedPresence(const FUniqueNetId& User, TSharedPtr<FOnlineUserPresence>& OutPresence) override;
	virtual EOnlineCachedResult::Type GetCachedPresenceForApp(const FUniqueNetId& LocalUserId, const FUniqueNetId& User, const FString& AppId, TSharedPtr<FOnlineUserPresence>& OutPresence) override;
	virtual void HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection) override;
	virtual void HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus) override;

private:
	void OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginStatus);
	void OnXmppLoginComplete(const FXmppUserJid& UserJid, bool bWasSuccessful, const FString& Error);
	void OnXmppPresenceReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppUserPresence>& Presence);

private:
	FUserPresenceMcpMap CachedPresence;
	FDelegateHandle OnXmppPresenceReceivedDelegateHandle;
	FDelegateHandle OnXmppLoginChangedDelegateHandle;
	FDelegateHandle OnXmppLoginCompleteDelegateHandle;
};
