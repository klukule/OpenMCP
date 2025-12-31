#pragma once

#include "GameServiceMcp.h"
#include "OnlineMessageInterface.h"

class FOnlineMessagesMcp : public IOnlineMessage, public FGameServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineMessagesMcp(FOnlineSubsystemMcp* InSubsystem) : FGameServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineMessagesMcp() override {}

	virtual bool EnumerateMessages(int32 LocalUserNum) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::EnumerateMessages is not implemented"));
		return false;
	}

	virtual bool GetMessageHeaders(int32 LocalUserNum, TArray<TSharedRef<class FOnlineMessageHeader>>& OutHeaders) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::GetMessageHeaders is not implemented"));
		return false;
	}

	virtual bool ClearMessageHeaders(int32 LocalUserNum) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::ClearMessageHeaders is not implemented"));
		return false;
	}

	virtual bool ReadMessage(int32 LocalUserNum, const FUniqueMessageId& MessageId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::ReadMessage is not implemented"));
		return false;
	}

	virtual TSharedPtr<class FOnlineMessage> GetMessage(int32 LocalUserNum, const FUniqueMessageId& MessageId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::GetMessage is not implemented"));
		return nullptr;
	}

	virtual bool ClearMessage(int32 LocalUserNum, const FUniqueMessageId& MessageId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::ClearMessage is not implemented"));
		return false;
	}

	virtual bool ClearMessages(int32 LocalUserNum) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::ClearMessages is not implemented"));
		return false;
	}

	virtual bool SendMessage(int32 LocalUserNum, const TArray<TSharedRef<const FUniqueNetId>>& RecipientIds, const FString& MessageType, const FOnlineMessagePayload& Payload) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::SendMessage is not implemented"));
		return false;
	}

	virtual bool DeleteMessage(int32 LocalUserNum, const FUniqueMessageId& MessageId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineMessagesMcp::DeleteMessage is not implemented"));
		return false;
	}
};
