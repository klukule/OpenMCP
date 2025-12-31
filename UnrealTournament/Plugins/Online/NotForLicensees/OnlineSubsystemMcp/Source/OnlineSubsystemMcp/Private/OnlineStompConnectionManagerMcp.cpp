#include "OnlineSubsystemMcpPCH.h"
#include "OnlineStompConnectionManagerMcp.h"

#include "OnlineStompClientMcp.h"

const FString DedicatedServerUserString = TEXT("dedicated-server");

FOnlineStompConnectionManagerMcp::FOnlineStompConnectionManagerMcp(FOnlineSubsystemMcp* InSubsystem)
	: FBaseServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.StompServiceMcp")) {}

void FOnlineStompConnectionManagerMcp::InitConnection(FOnlineStompClientMcp& Connection, const FUniqueNetId& UserId)
{
	const FOnlineIdentityMcpPtr Identity = McpSubsystem->GetMcpIdentityService();
	ensure(Identity.IsValid());

	const TSharedPtr<FUserOnlineAccount> UserAccount = Identity->GetUserAccount(UserId);
	if (UserAccount.IsValid() && !UserAccount->GetAccessToken().IsEmpty())
	{
		// Connection.HandleUserLoggedIn(GetBaseUrl(), UserId.ToString(), UserAccount->GetAccessToken());
	}
}

void FOnlineStompConnectionManagerMcp::InitDedicatedServerConnection(FOnlineStompClientMcp& Connection)
{
	const FOnlineIdentityMcpPtr Identity = McpSubsystem->GetMcpIdentityService();
	ensure(Identity.IsValid());

	const FString ServerClientId = McpSubsystem->GetClientId();
	const FString BaseUrl = GetBaseUrl();

	auto Init = [BaseUrl, Identity, ServerClientId, Connection]() mutable
	{
		const FString AccessToken = Identity->GetClientAuthTokenStr(ServerClientId);
		ensure(!AccessToken.IsEmpty());

		// if (BaseUrl != Connection.Url)
		// {
		// 	Connection.HandleUserLoggedOut();
		// }
		//
		// Connection.Url = BaseUrl;
		// Connection.UserId = DedicatedServerUserString;
		// Connection.AccessToken = AccessToken;
		// Connection.NextRetryDelaySeconds = 5.0f;
		// Connection.InitConnection();
	};

	const TSharedPtr<FClientOnlineAuth> ClientAuth = Identity->GetClientAuthTokenMcp(ServerClientId);
	if (ClientAuth->AuthToken.AuthState == EAuthTokenState::AuthValid)
	{
		Init();
	}
	else
	{
		// Delay initialization until after authentication completes
		AutoCompleteHandle = Identity->AddOnAuthClientCompleteDelegate_Handle(FOnAuthClientCompleteDelegate::CreateLambda([ServerClientId, this, &Init](bool bWasSuccessful, const FString& ClientId, const FString& ErrorStr)
		{
			if (bWasSuccessful && ServerClientId == ClientId)
			{
				Init();
				AutoCompleteHandle.Reset();
			}
		}));
	}
}

TSharedRef<IStompClient> FOnlineStompConnectionManagerMcp::GetConnection(const FUniqueNetId& UserId)
{
	if (McpSubsystem->IsDedicated())
	{
		if (!Connections.Contains(DedicatedServerUserString))
		{
			const TSharedRef<FOnlineStompClientMcp> Connection = MakeShared<FOnlineStompClientMcp>();
			InitDedicatedServerConnection(Connection.Get());
			Connections.Add(DedicatedServerUserString, Connection);
		}

		return Connections[DedicatedServerUserString];
	}
	else
	{
		const FString UserString = UserId.ToString();
		if (!Connections.Contains(UserString))
		{
			const TSharedRef<FOnlineStompClientMcp> Connection = MakeShared<FOnlineStompClientMcp>();
			InitConnection(Connection.Get(), UserId);
			Connections.Add(UserString, Connection);
		}

		return Connections[UserString];
	}
}

void FOnlineStompConnectionManagerMcp::HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus)
{
	const FString UserString = UserId.ToString();
	if (!Connections.Contains(UserString)) return;

	const TSharedRef<FOnlineStompClientMcp>& Connection = Connections[UserString];

	if (LoginStatus == ELoginStatus::NotLoggedIn)
	{
		Connection->HandleUserLoggedOut();
	}
	else
	{
		InitConnection(Connection.Get(), UserId);
	}
}
