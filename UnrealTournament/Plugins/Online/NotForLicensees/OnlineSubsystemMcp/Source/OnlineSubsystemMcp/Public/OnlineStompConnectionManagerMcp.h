#pragma once

class FOnlineStompConnectionManagerMcp : public FBaseServiceMcp, public TSharedFromThis<FOnlineStompConnectionManagerMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineStompConnectionManagerMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineStompConnectionManagerMcp() override {}

	void InitConnection(class FOnlineStompClientMcp& Connection, const FUniqueNetId& UserId);
	void InitDedicatedServerConnection(class FOnlineStompClientMcp& Connection);
	TSharedRef<IStompClient> GetConnection(const FUniqueNetId& UserId);

private:
	void HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus) override;

private:
	FDelegateHandle AutoCompleteHandle;
	TMap<FString, TSharedRef<class FOnlineStompClientMcp>> Connections;
	FDelegateHandle LoginChangHandle;
};
