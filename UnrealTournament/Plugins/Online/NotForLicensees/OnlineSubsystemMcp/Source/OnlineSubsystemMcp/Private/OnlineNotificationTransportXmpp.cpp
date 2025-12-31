#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineNotificationTransportXmpp.h"

#include "OnlineNotificationHandler.h"

const IOnlineNotificationTransportMessage* FOnlineNotificationTransportXmpp::Convert(const FOnlineNotification& Notification)
{
	return new FOnlineNotificationTransportMessageXmpp();
}

const FOnlineNotification& FOnlineNotificationTransportXmpp::Convert(const IOnlineNotificationTransportMessage* TransportMessage)
{
	return *(new FOnlineNotification());
}

bool FOnlineNotificationTransportXmpp::SendNotification(const FOnlineNotification& Notification)
{
	Convert(Notification);
	return true;
}

bool FOnlineNotificationTransportXmpp::ReceiveNotification(const IOnlineNotificationTransportMessage& TransportMessage)
{
	const FOnlineNotification XmppNotification(Convert(&TransportMessage));

	const FOnlineNotificationHandlerPtr OnlineNotificationHandler = OnlineSubsystemInstance->GetOnlineNotificationHandler();
	check(OnlineNotificationHandler.IsValid());

	OnlineNotificationHandler->DeliverNotification(XmppNotification);
	return true;
}
