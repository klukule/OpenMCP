#pragma once

#include "NboSerializer.h"
#include "OnlineSubsystemMcpPCH.h"

/**
 * Class used to write data into packets for sending via system link
 */
class FNboSerializeFromBufferMcp : public FNboSerializeFromBuffer
{
public:
	/**
	 * Initializes the buffer, size, and zeros the read offset
	 */
	FNboSerializeFromBufferMcp(const uint8* InData, int32 Length)
		: FNboSerializeFromBuffer(InData, Length)
	{
	}

	/**
	 * Reads a FOnlineSessionInfoMcp from the buffer
	 */
	friend inline FNboSerializeFromBufferMcp& operator>>(FNboSerializeFromBufferMcp& Ar, FOnlineSessionInfoMcp& SessionInfo)
	{
		check(SessionInfo.HostAddr.IsValid());

		FString Temp;
		Ar >> Temp;
		Ar >> *SessionInfo.HostAddr;

		SessionInfo.SessionId = MakeShared<FUniqueNetIdString>(Temp);
		return Ar;
	}

	/**
	 * Reads FUniqueNetIdString from the buffer
	 */
	friend inline FNboSerializeFromBufferMcp& operator>>(FNboSerializeFromBufferMcp& Ar, FUniqueNetIdString& UniqueId)
	{
		Ar >> UniqueId.UniqueNetIdStr;
		return Ar;
	}
};

/**
 * Serializes data in network byte order form into a buffer
 */
class FNboSerializeToBufferMcp : public FNboSerializeToBuffer
{
public:
	/** Default constructor zeros num bytes*/
	FNboSerializeToBufferMcp() :
		FNboSerializeToBuffer(512)
	{
	}

	/** Constructor specifying the size to use */
	FNboSerializeToBufferMcp(uint32 Size)
		: FNboSerializeToBuffer(Size)
	{
	}

	/**
	 * Adds a FOnlineSessionInfoMcp to the buffer
	 */
	friend inline FNboSerializeToBufferMcp& operator<<(FNboSerializeToBufferMcp& Ar, const FOnlineSessionInfoMcp& SessionInfo)
	{
		check(SessionInfo.HostAddr.IsValid());

		Ar << SessionInfo.SessionId->UniqueNetIdStr;
		Ar << *SessionInfo.HostAddr;

		return Ar;
	}

	/**
	 * Adds FUniqueNetIdString to the buffer
	 */
	friend inline FNboSerializeToBufferMcp& operator<<(FNboSerializeToBufferMcp& Ar, const FUniqueNetIdString& UniqueId)
	{
		Ar << UniqueId.UniqueNetIdStr;
		return Ar;
	}
};
