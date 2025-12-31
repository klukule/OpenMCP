#pragma once

#include "OnlineNotification.h"
#include "OnlineNotificationTransportInterface.h"

class FOnlineNotificationTransportMessageXmpp : public IOnlineNotificationTransportMessage {};

class FOnlineNotificationTransportXmpp : public IOnlineNotificationTransport
{
public:
	/**
	* Constructor
	*
	* @param InOnlineSubsystemInstance subsystem being used
	*/
	FOnlineNotificationTransportXmpp(FOnlineSubsystemMcp* InOnlineSubsystemInstance) : IOnlineNotificationTransport(InOnlineSubsystemInstance, TEXT("xmpp")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineNotificationTransportXmpp() override {}

	//~ Begin IOnlineNotificationTransport interface
	virtual const IOnlineNotificationTransportMessage* Convert(const FOnlineNotification& Notification) override;
	virtual const FOnlineNotification& Convert(const IOnlineNotificationTransportMessage* TransportMessage) override;
	virtual bool SendNotification(const FOnlineNotification& Notification) override;
	virtual bool ReceiveNotification(const IOnlineNotificationTransportMessage& TransportMessage) override;
	//~ End IOnlineNotificationTransport interface
};
