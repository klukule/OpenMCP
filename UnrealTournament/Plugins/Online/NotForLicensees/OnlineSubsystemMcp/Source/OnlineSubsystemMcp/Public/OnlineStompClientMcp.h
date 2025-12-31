#pragma once

#include "IStompClient.h"

class FOnlineStompClientMcp : public IStompClient, public TSharedFromThis<FOnlineStompClientMcp, ESPMode::ThreadSafe>
{
public:
	virtual void Connect(const FStompHeader& Header = FStompHeader()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::Connect is not implemented"));
	}

	virtual void Disconnect(const FStompHeader& Header = FStompHeader()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::Disconnect is not implemented"));
	}

	virtual bool IsConnected() override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::IsConnected is not implemented"));
		return false;
	}

	virtual FStompSubscriptionId Subscribe(const FString& Destination, const FStompSubscriptionEvent& EventCallback, const FStompRequestCompleted& CompletionCallback = FStompRequestCompleted()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::Subscribe is not implemented"));
		return FStompSubscriptionId();
	}

	virtual void Unsubscribe(FStompSubscriptionId Subscription, const FStompRequestCompleted& CompletionCallback = FStompRequestCompleted()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::Unsubscribe is not implemented"));
	}

	virtual void Send(const FString& Destination, const FStompBuffer& Body, const FStompHeader& Header = FStompHeader(), const FStompRequestCompleted& CompletionCallback = FStompRequestCompleted()) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::Send is not implemented"));
	}

	virtual FStompClientConnectedEvent& OnConnected() override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::OnConnected is not implemented"));
		static FStompClientConnectedEvent Event;
		return Event;
	}

	virtual FStompClientConnectionErrorEvent& OnConnectionError() override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::OnConnectionError is not implemented"));
		static FStompClientConnectionErrorEvent ConnectionErrorEvent;
		return ConnectionErrorEvent;
	}

	virtual FStompClientErrorEvent& OnError() override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::OnError is not implemented"));
		static FStompClientErrorEvent ErrorEvent;
		return ErrorEvent;
	}

	virtual FStompClientClosedEvent& OnClosed() override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineStompClientMcp::OnClosed is not implemented"));
		static FStompClientClosedEvent ClosedEvent;
		return ClosedEvent;
	}

	void HandleUserLoggedOut() {}
};
