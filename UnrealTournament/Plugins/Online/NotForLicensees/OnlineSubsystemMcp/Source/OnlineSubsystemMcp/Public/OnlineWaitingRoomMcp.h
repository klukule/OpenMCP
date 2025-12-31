#pragma once

class ONLINESUBSYSTEMMCP_API FOnlineWaitingRoomMcp : public FBaseServiceMcp, public TSharedFromThis<FOnlineWaitingRoomMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineWaitingRoomMcp(FOnlineSubsystemMcp* InSubsystem) : FBaseServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineWaitingRoomMcp() override {}

	void Tick(float DeltaTime) {}
};
