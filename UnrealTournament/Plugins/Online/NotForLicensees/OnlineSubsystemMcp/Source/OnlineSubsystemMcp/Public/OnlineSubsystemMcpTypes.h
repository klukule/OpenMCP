#pragma once

#include "Engine.h"
#include "IPAddress.h"
#include "OnlineSessionInterfaceMcp.h"
#include "OnlineSubsystemTypes.h"

/** 
 * Implementation of session information
 */
class FOnlineSessionInfoMcp : public FOnlineSessionInfo
{
protected:
	/** Hidden on purpose */
	FOnlineSessionInfoMcp(const FOnlineSessionInfoMcp& Src) {}

	/** Hidden on purpose */
	FOnlineSessionInfoMcp& operator=(const FOnlineSessionInfoMcp& Src)
	{
		return *this;
	}

PACKAGE_SCOPE:
	/** Constructor for LAN sessions */
	FOnlineSessionInfoMcp();

	/** Constructor for sessions that represent a MCP lobby or an advertised server session */
	FOnlineSessionInfoMcp(const TSharedPtr<const FUniqueNetIdString>& InSessionId);


	/** 
	 * Initialize a MCP session info with the address of this machine
	 */
	void Init();

	/** 
	 * Initialize a MCP session info with the address of this machine
	 */
	void InitLAN();

	/** The ip & port that the host is listening on */
	TSharedPtr<FInternetAddr> HostAddr;
	/** Last updated time */
	FString LastUpdated;
	/** Unique Id of the session */
	TSharedPtr<const FUniqueNetIdString> SessionId;

public:
	virtual ~FOnlineSessionInfoMcp() {}

	virtual const uint8* GetBytes() const override
	{
		return NULL;
	}

	virtual int32 GetSize() const override
	{
		return sizeof(FOnlineSessionInfoMcp);
	}

	virtual bool IsValid() const override
	{
		return SessionId.IsValid() && SessionId->IsValid() && HostAddr.IsValid() && HostAddr->IsValid();
	}

	virtual FString ToString() const override
	{
		return SessionId.IsValid() ? SessionId->ToString() : TEXT("INVALID");
	}

	virtual FString ToDebugString() const override
	{
		const FString SessionIdStr = SessionId.IsValid() ? SessionId->ToDebugString() : TEXT("INVALID");
		const FString HostAddrStr = HostAddr.IsValid() ? HostAddr->ToString(true) : TEXT("INVALID");

		return FString::Printf(TEXT("HostIP: %s SessionId: %s"), *HostAddrStr, *SessionIdStr);
	}

	virtual const FUniqueNetId& GetSessionId() const override
	{
		static const FUniqueNetIdString InvalidId(TEXT("Invalid"));
		return SessionId.IsValid() ? *SessionId : InvalidId;
	}
};
