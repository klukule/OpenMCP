#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineFriendsMcp.h"

#include "XmppMessages.h"

// ----------------------------------------------------------------------------------------------------
// FOnlineBlockedPlayerMcp

TSharedRef<const FUniqueNetId> FOnlineBlockedPlayerMcp::GetUserId() const
{
	return UserId;
}

FString FOnlineBlockedPlayerMcp::GetRealName() const
{
	FString Result;
	GetAccountData(TEXT("realName"), Result);
	return Result;
}

FString FOnlineBlockedPlayerMcp::GetDisplayName(const FString& Platform) const
{
	FString Result;
	GetAccountData(TEXT("displayName"), Result);
	return Result;
}

bool FOnlineBlockedPlayerMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return GetAccountData(AttrName, OutAttrValue);
}

bool FOnlineBlockedPlayerMcp::GetAccountData(const FString& AttrName, FString& OutAttrValue) const
{
	if (const FString* Result = AccountData.Find(AttrName))
	{
		OutAttrValue = *Result;
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------------------------------
// FOnlineFriendMcp

TSharedRef<const FUniqueNetId> FOnlineFriendMcp::GetUserId() const
{
	return UserId;
}

FString FOnlineFriendMcp::GetRealName() const
{
	FString Result;
	GetAccountData(TEXT("realName"), Result);
	return Result;
}

FString FOnlineFriendMcp::GetDisplayName(const FString& Platform) const
{
	FString Result;
	GetAccountData(TEXT("displayName"), Result);
	return Result;
}

bool FOnlineFriendMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return GetAccountData(AttrName, OutAttrValue);
}

EInviteStatus::Type FOnlineFriendMcp::GetInviteStatus() const
{
	return ToInviteStatus(InviteStatus, InviteDirection);
}

const FOnlineUserPresence& FOnlineFriendMcp::GetPresence() const
{
	static FOnlineUserPresence DefaultPresence;

	if (!McpSubsystem) return DefaultPresence;
	if (!McpSubsystem->GetPresenceInterface().IsValid()) return DefaultPresence;

	TSharedPtr<FOnlineUserPresence> Presence;
	if (McpSubsystem->GetPresenceInterface()->GetCachedPresence(*UserId, Presence) == EOnlineCachedResult::Success && Presence.IsValid())
	{
		return *Presence;
	}

	return DefaultPresence;
}

bool FOnlineFriendMcp::GetAccountData(const FString& AttrName, FString& OutAttrValue) const
{
	if (const FString* Result = AccountData.Find(AttrName))
	{
		OutAttrValue = *Result;
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------------------------------
// FOnlineRecentPlayerMcp

TSharedRef<const FUniqueNetId> FOnlineRecentPlayerMcp::GetUserId() const
{
	return UserId;
}

FString FOnlineRecentPlayerMcp::GetRealName() const
{
	FString Result;
	GetAccountData(TEXT("realName"), Result);
	return Result;
}

FString FOnlineRecentPlayerMcp::GetDisplayName(const FString& Platform) const
{
	FString Result;
	GetAccountData(TEXT("displayName"), Result);
	return Result;
}

bool FOnlineRecentPlayerMcp::GetUserAttribute(const FString& AttrName, FString& OutAttrValue) const
{
	return GetAccountData(AttrName, OutAttrValue);
}

FDateTime FOnlineRecentPlayerMcp::GetLastSeen() const
{
	return LastSeen;
}

bool FOnlineRecentPlayerMcp::GetAccountData(const FString& AttrName, FString& OutAttrValue) const
{
	if (const FString* Result = AccountData.Find(AttrName))
	{
		OutAttrValue = *Result;
		return true;
	}
	return false;
}

// ----------------------------------------------------------------------------------------------------
// FOnlineFriendsMcp

FString FOnlineFriendsMcp::BlockedPlayersDefaultListName = TEXT("BlockedPlayers");

FOnlineFriendsMcp::FOnlineFriendsMcp(FOnlineSubsystemMcp* InSubsystem)
	: FGameServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineFriendsMcp")),
	  QueryFriendsListUrl(TEXT("/api/public/friends/`id?includePending=true")),
	  DeleteFriendsListUrl(TEXT("/api/public/friends/`id")),
	  SendInviteUrl(TEXT("/api/public/friends/`id/`friend")),
	  SendBlockUrl(TEXT("/api/public/blocklist/`id/`block")),
	  SendUnBlockUrl(TEXT("/api/public/blocklist/`id/`block")),
	  AcceptInviteUrl(TEXT("/api/public/friends/`id/`friend")),
	  RejectInviteUrl(TEXT("/api/public/friends/`id/`friend")),
	  DeleteFriendUrl(TEXT("/api/public/friends/`id/`friend")),
	  QueryRecentPlayersUrl(TEXT("/api/public/list/`namespace/`id/recentPlayers")),
	  QueryBlockedPlayersUrl(TEXT("/api/public/blocklist/`id"))
{
	GConfig->GetString(*IniSectionName, TEXT("QueryFriendsListUrl"), QueryFriendsListUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("DeleteFriendsListUrl"), DeleteFriendsListUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("SendInviteUrl"), SendInviteUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("SendBlockUrl"), SendBlockUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("SendBlockUrl"), SendUnBlockUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("AcceptInviteUrl"), AcceptInviteUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("RejectInviteUrl"), RejectInviteUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("DeleteFriendUrl"), DeleteFriendUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryRecentPlayersUrl"), QueryRecentPlayersUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("QueryBlockedPlayersUrl"), QueryBlockedPlayersUrl, GEngineIni);
}

bool FOnlineFriendsMcp::ReadFriendsList(int32 LocalUserNum, const FString& ListName, const FOnReadFriendsListComplete& Delegate)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString()});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::ReadFriendsList_HttpRequestComplete, Delegate);
		HttpRequest->SetURL(GetBaseUrl() + QueryFriendsListUrl.Replace(TEXT("`id"), *UserId->ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting ReadFriendsList request."));
		if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			FriendRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("ReadFriendsList request failed. %s"), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserNum, false, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::DeleteFriendsList(int32 LocalUserNum, const FString& ListName, const FOnDeleteFriendsListComplete& Delegate)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString()});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::DeleteFriendsList_HttpRequestComplete, Delegate);
		HttpRequest->SetURL(GetBaseUrl() + DeleteFriendsListUrl.Replace(TEXT("`id"), *UserId->ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("DELETE"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting DeleteFriendsList request."));
		if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			FriendRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("DeleteFriendsList request failed. %s"), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserNum, false, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::SendInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName, const FOnSendInviteComplete& Delegate)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(LocalUserNum, FriendId.ToString());
		if (!FriendEntry.IsValid())
		{
			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString(FriendId)});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::SendInvite_HttpRequestComplete, Delegate);
			HttpRequest->SetURL(GetBaseUrl() + SendInviteUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`friend"), *FriendId.ToString()));
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("POST"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting SendInvite request."));
			if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				FriendRequests.Remove(HttpRequest);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Already invited friend=%s."), *FriendId.ToString());
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("SendInvite request failed. %s"), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserNum, false, FriendId, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::AcceptInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName, const FOnAcceptInviteComplete& Delegate)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(LocalUserNum, FriendId.ToString());
		if (FriendEntry.IsValid())
		{
			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString(FriendId)});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::AcceptInvite_HttpRequestComplete, Delegate);
			HttpRequest->SetURL(GetBaseUrl() + AcceptInviteUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`friend"), *FriendId.ToString()));
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("POST"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting AcceptInvite request."));
			if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				FriendRequests.Remove(HttpRequest);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("No cached friend=%s. Read friends list first."), *FriendId.ToString());
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("AcceptInvite request failed. %s"), *ErrorStr);
	Delegate.ExecuteIfBound(LocalUserNum, false, FriendId, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::RejectInvite(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(LocalUserNum, FriendId.ToString());
		if (FriendEntry.IsValid())
		{
			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString(FriendId)});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::RejectInvite_HttpRequestComplete);
			HttpRequest->SetURL(GetBaseUrl() + RejectInviteUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`friend"), *FriendId.ToString()));
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("DELETE"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting RejectInvite request."));
			if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				FriendRequests.Remove(HttpRequest);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("No cached friend=%s. Read friends list first."), *FriendId.ToString());
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("RejectInvite request failed. %s"), *ErrorStr);
	TriggerOnRejectInviteCompleteDelegates(LocalUserNum, false, FriendId, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::GetFriendsList(int32 LocalUserNum, const FString& ListName, TArray<TSharedRef<FOnlineFriend>>& OutFriends)
{
	OutFriends.Empty();

	const IOnlineIdentityPtr OssIdentityMcp = McpSubsystem->GetIdentityInterface();
	if (!OssIdentityMcp.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::GetFriendsList - OssIdentityMcp invalid"));
		return false;
	}

	const TSharedPtr<const FUniqueNetId> UserId = OssIdentityMcp->GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::GetFriendsList - UserId invalid"));
		return false;
	}

	const FOnlineFriendsListMcp* FriendsList = FriendsLists.Find(UserId->ToString());
	if (!FriendsList)
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::GetFriendsList - Unable to find friends lists for %s"), *UserId->ToString());
		return false;
	}

	for (const TSharedRef<FOnlineFriendMcp>& Friend : FriendsList->Friends)
	{
		OutFriends.Add(Friend);
	}
	return true;
}

TSharedPtr<FOnlineFriend> FOnlineFriendsMcp::GetFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName)
{
	const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(LocalUserNum, FriendId.ToString());
	return FriendEntry;
}

bool FOnlineFriendsMcp::DeleteFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(LocalUserNum, FriendId.ToString());
		if (FriendEntry.IsValid())
		{
			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			FriendRequests.Add(HttpRequest, {LocalUserNum, ListName, FUniqueNetIdString(FriendId)});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::DeleteFriend_HttpRequestComplete);
			HttpRequest->SetURL(GetBaseUrl() + DeleteFriendUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`friend"), *FriendId.ToString()));
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("DELETE"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting DeleteFriend request."));
			if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				FriendRequests.Remove(HttpRequest);
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("No cached friend=%s. Read friends list first."), *FriendId.ToString());
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("DeleteFriend request failed. %s"), *ErrorStr);
	TriggerOnDeleteFriendCompleteDelegates(LocalUserNum, false, FriendId, ListName, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::IsFriend(const FUniqueNetId& LocalUserId, const FUniqueNetId& FriendId)
{
	if (!LocalUserId.IsValid()) return false;

	FOnlineFriendsListMcp* FriendsList = FriendsLists.Find(LocalUserId.ToString());

	if (FriendsList)
	{
		const TSharedRef<FOnlineFriendMcp>* ExistingFriend = FriendsList->Friends.FindByPredicate([&](const TSharedPtr<FOnlineFriendMcp>& Friend)
		{
			return *Friend->GetUserId() == FriendId;
		});

		return ExistingFriend != nullptr && (*ExistingFriend)->GetInviteStatus() == EInviteStatus::Accepted;
	}

	return false;
}

bool FOnlineFriendsMcp::IsFriend(int32 LocalUserNum, const FUniqueNetId& FriendId, const FString& ListName)
{
	const TSharedPtr<FOnlineFriendMcp> Friend = FindFriendEntry(LocalUserNum, FriendId.ToString());
	return Friend.IsValid() && Friend->GetInviteStatus() == EInviteStatus::Accepted;
}

bool FOnlineFriendsMcp::QueryRecentPlayers(const FUniqueNetId& UserId, const FString& Namespace)
{
	FString ErrorStr;
	if (!Namespace.IsEmpty())
	{
		if (ValidateRecentPlayersRequest(UserId, ErrorStr))
		{
			const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			RecentPlayerRequests.Add(HttpRequest, {FUniqueNetIdString(UserId), Namespace});
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::QueryRecentPlayers_HttpRequestComplete);
			HttpRequest->SetURL(GetBaseUrl() + QueryRecentPlayersUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`namespace"), *Namespace));
			HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			HttpRequest->SetVerb(TEXT("GET"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting QueryRecentPlayers request."));
			if (McpSubsystem->ProcessRequestAsUser(*this, UserId, HttpRequest, ErrorStr))
			{
				return true;
			}
			else
			{
				RecentPlayerRequests.Remove(HttpRequest);
			}
		}
	}
	else
	{
		ErrorStr = TEXT("No namespace specified");
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryRecentPlayers request failed. %s"), *ErrorStr);
	TriggerOnQueryRecentPlayersCompleteDelegates(UserId, Namespace, false, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::GetRecentPlayers(const FUniqueNetId& UserId, const FString& Namespace, TArray<TSharedRef<FOnlineRecentPlayer>>& OutRecentPlayers)
{
	OutRecentPlayers.Empty();

	if (UserId.IsValid())
	{
		const auto UserPlayerList = RecentPlayersLists.Find(UserId.ToString());
		if (UserPlayerList)
		{
			if (!Namespace.IsEmpty())
			{
				auto NamespacePlayerList = UserPlayerList->Find(Namespace);
				if (NamespacePlayerList)
				{
					for (auto RecentPlayer : *NamespacePlayerList)
					{
						OutRecentPlayers.Add(RecentPlayer.Value);
					}
					return true;
				}
				return false;
			}
			else
			{
				for (auto NamespacePlayerList : *UserPlayerList)
				{
					for (auto Player : NamespacePlayerList.Value)
					{
						OutRecentPlayers.Add(Player.Value);
					}
				}
				return true;
			}
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::GetRecentPlayers - UserId invalid"));
	}
	return false;
}

bool FOnlineFriendsMcp::BlockPlayer(int32 LocalUserNum, const FUniqueNetId& PlayerId)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		FString BlockedUserIdString = PlayerId.ToString();
		auto BlockList = BlockedPlayersLists.FindOrAdd(UserId->ToString()).FindOrAdd(BlockedPlayersDefaultListName);
		if (!BlockList.Contains(BlockedUserIdString))
		{
			BlockList.Add(BlockedUserIdString, MakeShared<FOnlineBlockedPlayerMcp>(BlockedUserIdString));
		}

		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		FriendRequests.Add(HttpRequest, {LocalUserNum, BlockedPlayersDefaultListName, FUniqueNetIdString(PlayerId)});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::SendBlock_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + SendBlockUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`block"), *PlayerId.ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("POST"));

		UE_LOG_ONLINE(Verbose, TEXT("STarting SendBlock request."));
		if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			FriendRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("Block player request failed. %s"), *ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::UnblockPlayer(int32 LocalUserNum, const FUniqueNetId& PlayerId)
{
	FString ErrorStr;
	TSharedPtr<const FUniqueNetId> UserId;
	if (ValidateFriendRequest(LocalUserNum, UserId, ErrorStr))
	{
		BlockedPlayersLists.FindOrAdd(UserId->ToString()).FindOrAdd(BlockedPlayersDefaultListName).Remove(PlayerId.ToString());
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		FriendRequests.Add(HttpRequest, {LocalUserNum, BlockedPlayersDefaultListName, FUniqueNetIdString(PlayerId)});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::SendUnblock_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + SendUnBlockUrl.Replace(TEXT("`id"), *UserId->ToString()).Replace(TEXT("`block"), *PlayerId.ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("DELETE"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting SendUnblock request."));

		if (McpSubsystem->ProcessRequestAsUser(*this, *UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			FriendRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("Unblock request failed. %s"), *ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::IsPlayerBlocked(const FUniqueNetId& LocalUserId, const FUniqueNetId& PeerUserId) const
{
	if (!LocalUserId.IsValid() || !PeerUserId.IsValid())
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::IsPlayerBlocked - LocalUserId %s, PeerUserId %s"), LocalUserId.IsValid() ? TEXT("valid") : TEXT("invalid"), PeerUserId.IsValid() ? TEXT("valid") : TEXT("invalid"));
		return false;
	}

	const auto PlayerBlockList = BlockedPlayersLists.Find(LocalUserId.ToString());
	if (!PlayerBlockList)
	{
		return false;
	}

	const FString PeerUserIdString = PeerUserId.ToString();
	for (auto BlockedPlayersNamespaceIt = PlayerBlockList->CreateConstIterator(); BlockedPlayersNamespaceIt; ++BlockedPlayersNamespaceIt)
	{
		if (BlockedPlayersNamespaceIt.Value().Contains(PeerUserIdString))
		{
			return true;
		}
	}
	return false;
}

bool FOnlineFriendsMcp::QueryBlockedPlayers(const FUniqueNetId& UserId)
{
	FString ErrorStr;
	if (ValidateBlockedPlayersRequest(UserId, ErrorStr))
	{
		const TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		BlockedPlayerRequests.Add(HttpRequest, {FUniqueNetIdString(UserId), BlockedPlayersDefaultListName});
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineFriendsMcp::QueryBlockedPlayers_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + QueryBlockedPlayersUrl.Replace(TEXT("`id"), *UserId.ToString()));
		HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting QueryBlockedPlayers request."));

		if (McpSubsystem->ProcessRequestAsUser(*this, UserId, HttpRequest, ErrorStr))
		{
			return true;
		}
		else
		{
			BlockedPlayerRequests.Remove(HttpRequest);
		}
	}

	UE_LOG_ONLINE(Warning, TEXT("QueryBlockedPlayers request failed. %s"), *ErrorStr);
	TriggerOnQueryBlockedPlayersCompleteDelegates(UserId, false, ErrorStr);
	return false;
}

bool FOnlineFriendsMcp::GetBlockedPlayers(const FUniqueNetId& UserId, TArray<TSharedRef<FOnlineBlockedPlayer>>& OutBlockedPlayers)
{
	OutBlockedPlayers.Empty();
	if (UserId.IsValid())
	{
		const auto BlockedPlayersList = BlockedPlayersLists.Find(UserId.ToString());
		if (BlockedPlayersList)
		{
			for (auto BlockedPlayersNamespaceIt = BlockedPlayersList->CreateConstIterator(); BlockedPlayersNamespaceIt; ++BlockedPlayersNamespaceIt)
			{
				for (auto BlockedPlayersIt = BlockedPlayersNamespaceIt.Value().CreateConstIterator(); BlockedPlayersIt; ++BlockedPlayersIt)
				{
					OutBlockedPlayers.Add(BlockedPlayersIt.Value());
				}
			}
		}
		return true;
	}

	UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::GetBlockedPlayers - UserId invalid"));
	return false;
}

void FOnlineFriendsMcp::DumpBlockedPlayers() const
{
	UE_LOG_ONLINE(Display, TEXT("Blocked Players"));

	for (auto UserIt = BlockedPlayersLists.CreateConstIterator(); UserIt; ++UserIt)
	{
		UE_LOG_ONLINE(Display, TEXT("User: %s"), *UserIt.Key());

		for (auto BlockedPlayersNamespaceIt = UserIt.Value().CreateConstIterator(); BlockedPlayersNamespaceIt; ++BlockedPlayersNamespaceIt)
		{
			UE_LOG_ONLINE(Display, TEXT("  Namespace: %s"), *BlockedPlayersNamespaceIt.Key());

			for (auto BlockedPlayersIt = BlockedPlayersNamespaceIt.Value().CreateConstIterator(); BlockedPlayersIt; ++BlockedPlayersIt)
			{
				FString BlockedPlayerId = BlockedPlayersIt.Key();
				const TSharedRef<FOnlineBlockedPlayerMcp> BlockedPlayerIdData = BlockedPlayersIt.Value();

				ensure(BlockedPlayerId == *BlockedPlayerIdData->GetUserId()->ToString());

				UE_LOG_ONLINE(Display, TEXT("    %s"), *BlockedPlayerId);
			}
		}
	}
}

void FOnlineFriendsMcp::HandleXmppConnectionCreated(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineFriendsMcp::HandleXmppConnectionCreated"));
	if (Connection->Messages().IsValid())
	{
		OnXmppMessageReceivedDelegateHandle = Connection->Messages()->OnReceiveMessage().AddThreadSafeSP(this, &FOnlineFriendsMcp::OnXmppMessageReceived);
	}

	OnXmppLoginChangedDelegateHandle = Connection->OnLoginChanged().AddThreadSafeSP(this, &FOnlineFriendsMcp::OnXmppLoginChanged);
}

void FOnlineFriendsMcp::HandleXmppConnectionRemoved(const TSharedRef<IXmppConnection>& Connection)
{
	UE_LOG_ONLINE(Verbose, TEXT("FOnlineFriendsMcp::HandleXmppConnectionCreated"));
	if (Connection->Messages().IsValid())
	{
		Connection->Messages()->OnReceiveMessage().Remove(OnXmppMessageReceivedDelegateHandle);
	}
	Connection->OnLoginChanged().Remove(OnXmppLoginChangedDelegateHandle);
}

void FOnlineFriendsMcp::HandleLoginChanged(const FUniqueNetId& UserId, ELoginStatus::Type LoginStatus)
{
	if (LoginStatus == ELoginStatus::NotLoggedIn)
	{
		RecentPlayersLists.Remove(UserId.ToString());
		FriendsLists.Remove(UserId.ToString());
	}
}

void FOnlineFriendsMcp::PreUnload()
{
	for (auto It = FriendRequests.CreateConstIterator(); It; ++It)
	{
		It.Key()->CancelRequest();
	}
	FriendRequests.Empty();

	for (auto It = RecentPlayerRequests.CreateConstIterator(); It; ++It)
	{
		It.Key()->CancelRequest();
	}
	RecentPlayerRequests.Empty();

	for (auto It = BlockedPlayerRequests.CreateConstIterator(); It; ++It)
	{
		It.Key()->CancelRequest();
	}
	BlockedPlayerRequests.Empty();
}

TSharedPtr<FOnlineFriendMcp> FOnlineFriendsMcp::FindFriendEntry(int32 LocalUserNum, const FString& FriendId, bool bAddIfMissing /*= false*/)
{
	const TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid()) return nullptr;

	FOnlineFriendsListMcp* FriendsList = FriendsLists.Find(UserId->ToString());
	if (!FriendsList && bAddIfMissing)
	{
		FriendsList = &FriendsLists.Add(UserId->ToString());
	}

	if (FriendsList)
	{
		TSharedRef<FOnlineFriendMcp>* ExistingFriend = FriendsList->Friends.FindByPredicate([&](const TSharedPtr<FOnlineFriendMcp>& Friend)
		{
			return Friend->GetUserId()->ToString() == FriendId;
		});

		if (!ExistingFriend && bAddIfMissing)
		{
			TSharedRef<FOnlineFriendMcp> NewFriend = MakeShared<FOnlineFriendMcp>(McpSubsystem, FriendId, "", "");
			FriendsList->Friends.Add(NewFriend);
			return NewFriend;
		}

		if (ExistingFriend)
		{
			return *ExistingFriend;
		}
	}

	return nullptr;
}

bool FOnlineFriendsMcp::UpdateFriendEntry(int32 LocalUserNum, const FString& FriendId, const FOnlineFriendMcp& FriendMcp, bool bAddIfMissing)
{
	const TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid()) return false;

	FOnlineFriendsListMcp& FriendsList = FriendsLists.FindOrAdd(UserId->ToString());
	const TSharedRef<FOnlineFriendMcp>* ExistingFriend = FriendsList.Friends.FindByPredicate([&](const TSharedPtr<FOnlineFriendMcp>& Friend)
	{
		return Friend->GetUserId()->ToString() == FriendId;
	});
	if (ExistingFriend)
	{
		**ExistingFriend = FriendMcp;
		return true;
	}
	if (bAddIfMissing)
	{
		const TSharedRef<FOnlineFriendMcp> NewFriend = MakeShared<FOnlineFriendMcp>(FriendMcp);
		FriendsList.Friends.Add(NewFriend);
		return true;
	}
	return false;
}

bool FOnlineFriendsMcp::DeleteFriendEntry(int32 LocalUserNum, const FString& FriendId)
{
	const TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid()) return false;

	FOnlineFriendsListMcp* FriendsList = FriendsLists.Find(UserId->ToString());
	if (!FriendsList) return false;

	for (int Index = 0; Index < FriendsList->Friends.Num(); ++Index)
	{
		if (FriendsList->Friends[Index]->GetUserId()->ToString() == FriendId)
		{
			FriendsList->Friends.RemoveAtSwap(Index);
			return true;
		}
	}
	return false;
}

bool FOnlineFriendsMcp::DeleteFriendList(int32 LocalUserNum)
{
	const TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(LocalUserNum);
	if (!UserId.IsValid()) return false;

	FriendsLists.Remove(UserId->ToString());
	return true;
}

bool FOnlineFriendsMcp::ValidateBlockedPlayersRequest(const FUniqueNetId& UserId, FString& OutErrorStr) const
{
	OutErrorStr = TEXT("");

	if (!UserId.IsValid())
	{
		OutErrorStr = TEXT("Invalid userid");
		return false;
	}

	for (auto Pair : BlockedPlayerRequests)
	{
		if (Pair.Value.UserId == UserId)
		{
			OutErrorStr = FString::Printf(TEXT("Already pending for UserId=%s"), *UserId.ToString());
			return false;
		}
	}

	return true;
}

bool FOnlineFriendsMcp::ValidateFriendRequest(int32 LocalUserNum, TSharedPtr<const FUniqueNetId>& OutUserId, FString& OutErrorStr) const
{
	OutErrorStr = TEXT("");

	if (LocalUserNum < 0 || LocalUserNum >= MAX_LOCAL_PLAYERS)
	{
		OutErrorStr = FString::Printf(TEXT("Invalid LocalUserNum=%d"), LocalUserNum);
		return false;
	}

	IOnlineIdentityPtr Identity = McpSubsystem->GetIdentityInterface();
	if (Identity.IsValid())
	{
		OutUserId = Identity->GetUniquePlayerId(LocalUserNum);
	}

	if (!OutUserId.IsValid())
	{
		OutErrorStr = TEXT("Invalid userid");
	}

	return OutErrorStr.IsEmpty();
}

bool FOnlineFriendsMcp::ValidateRecentPlayersRequest(const FUniqueNetId& UserId, FString& OutErrorStr) const
{
	OutErrorStr = TEXT("");
	if (!UserId.IsValid())
	{
		OutErrorStr = TEXT("Invalid userid");
		return false;
	}

	for (auto Pair : RecentPlayerRequests)
	{
		if (Pair.Value.UserId == UserId)
		{
			OutErrorStr = FString::Printf(TEXT("Already pending for UserId=%s"), *UserId.ToString());
			return false;
		}
	}

	return true;
}

void FOnlineFriendsMcp::ReadFriendsList_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnReadFriendsListComplete Delegate)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.ReadFriendsList"));
	
	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("ReadFriendsList request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		FString ResponseStrJson = TEXT("{\"friends\":") + ResponseStr + TEXT("}");
		TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(PendingFriendOp.LocalUserNum);

		if (UserId.IsValid())
		{
			TSharedPtr<FJsonObject> JsonObject;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStrJson);
			if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
			{
				FOnlineFriendsListMcp& FriendsList = FriendsLists.FindOrAdd(UserId->ToString());
				TArray<TSharedPtr<FJsonValue>> JsonFriends = JsonObject->GetArrayField(TEXT("friends"));

				FriendsList.Friends.Empty(JsonFriends.Num());

				for (TSharedPtr<FJsonValue> JsonFriendValue : JsonFriends)
				{
					TSharedPtr<FJsonObject> JsonFriend = JsonFriendValue->AsObject();
					if (!JsonFriend.IsValid()) continue;
					if (!JsonFriend->HasField(TEXT("accountId"))) continue;

					FString AccountId = JsonFriend->GetStringField(TEXT("accountId"));
					FString Direction = JsonFriend->GetStringField(TEXT("direction"));
					FString Status = JsonFriend->GetStringField(TEXT("status"));

					TSharedRef<FOnlineFriendMcp> FriendEntry = MakeShared<FOnlineFriendMcp>(McpSubsystem, AccountId, Status, Direction);
					FriendsList.Friends.Add(FriendEntry);
				}
				UE_LOG_ONLINE(Verbose, TEXT("You have %d friends"), FriendsList.Friends.Num());

				// Query presence for each friend
				TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(*UserId);
				if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
				{
					for (auto FriendIt = FriendsList.Friends.CreateConstIterator(); FriendIt; ++FriendIt)
					{
						TSharedRef<FOnlineFriendMcp> Friend = *FriendIt;
						XmppConnection->Presence()->QueryPresence(Friend->GetUserId()->ToString());
					}
				}

				bSuccess = true;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStrJson);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("ReadFriendsList request failed. %s"), *ErrorStr);
	}
	Delegate.ExecuteIfBound(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::DeleteFriendsList_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnDeleteFriendsListComplete Delegate)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.DeleteFriendsList"));

	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("DeleteFriendsList request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		DeleteFriendList(PendingFriendOp.LocalUserNum);
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("DeleteFriendsList request failed. %s"), *ErrorStr);
	}
	Delegate.ExecuteIfBound(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::SendInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnSendInviteComplete Delegate)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.SendInvite"));
	
	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("SendInvite request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString(), true);
		if (FriendEntry.IsValid())
		{
			FriendEntry->InviteStatus = TEXT("PENDING");
			FriendEntry->InviteDirection = TEXT("OUTBOUND");
			TriggerOnFriendsChangeDelegates(PendingFriendOp.LocalUserNum);
		}
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("SendInvite request failed. %s"), *ErrorStr);
	}
	Delegate.ExecuteIfBound(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::AcceptInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded, FOnAcceptInviteComplete Delegate)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.AcceptInvite"));
	
	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("AcceptInvite request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		const TSharedPtr<FOnlineFriendMcp> FriendEntry = FindFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString(), true);
		if (FriendEntry.IsValid())
		{
			FriendEntry->InviteStatus = TEXT("ACCEPTED");
			TriggerOnFriendsChangeDelegates(PendingFriendOp.LocalUserNum);

			// Broadcast presence update
			TSharedPtr<const FUniqueNetId> UserId = McpSubsystem->GetIdentityInterface()->GetUniquePlayerId(PendingFriendOp.LocalUserNum);
			if (UserId.IsValid())
			{
				TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(*UserId);
				if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
				{
					XmppConnection->Presence()->UpdatePresence(XmppConnection->Presence()->GetPresence());
				}
			}
		}
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("AcceptInvite request failed. %s"), *ErrorStr);
	}
	Delegate.ExecuteIfBound(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::RejectInvite_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.RejectInvite"));
	
	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("RejectInvite request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		DeleteFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString());
		TriggerOnFriendsChangeDelegates(PendingFriendOp.LocalUserNum);
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RejectInvite request failed. %s"), *ErrorStr);
	}
	TriggerOnRejectInviteCompleteDelegates(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::DeleteFriend_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.DeleteFriend"));
	
	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("DeleteFriend request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("DeleteFriendsList request failed. %s"), *ErrorStr);
	}
	DeleteFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString());
	TriggerOnDeleteFriendCompleteDelegates(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::QueryRecentPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.QueryRecentPlayers"));

	FPendingUserRequest PendingOp = RecentPlayerRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult) || (HttpResponse.IsValid() && HttpResponse->GetResponseCode() == 404))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("QueryRecentPlayers request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		if (HttpResponse->GetResponseCode() != 404)
		{
			FString ResponseStrJson = TEXT("{\"recentplayers\":") + ResponseStr + TEXT("}");
			TSharedPtr<FJsonObject> JsonObject;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStr);
			if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
			{
				TArray<TSharedPtr<FJsonValue>> JsonRecentPlayers = JsonObject->GetArrayField(TEXT("recentplayers"));

				TMap<FString, TSharedRef<FOnlineRecentPlayerMcp>> RecentPlayers = RecentPlayersLists.FindOrAdd(PendingOp.UserId.ToString()).FindOrAdd(PendingOp.Namespace);
				RecentPlayers.Empty(JsonRecentPlayers.Num());

				for (const TSharedPtr<FJsonValue>& JsonRecentPlayer : JsonRecentPlayers)
				{
					TSharedRef<FOnlineRecentPlayerMcp> RecentPlayerEntry = MakeShared<FOnlineRecentPlayerMcp>(JsonRecentPlayer->AsString());
					RecentPlayers.Add(JsonRecentPlayer->AsString(), RecentPlayerEntry);
				}

				UE_LOG_ONLINE(Verbose, TEXT("You have %d blocked players"), RecentPlayers.Num());
				bSuccess = true;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryRecentPlayers request failed. %s"), *ErrorStr);
	}
	
	TriggerOnQueryRecentPlayersCompleteDelegates(PendingOp.UserId, PendingOp.Namespace, bSuccess, ErrorStr);
}

void FOnlineFriendsMcp::SendBlock_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.BlockPlayer"));

	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("BlockedPlayer request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("BlockPlayer request failed. %s"), *ErrorStr);
	}
	DeleteFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString());
	TriggerOnBlockedPlayerCompleteDelegates(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::SendUnblock_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.UnblockPlayer"));

	FPendingFriendOp PendingFriendOp = FriendRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("UnlockedPlayer request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		bSuccess = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("UnblockPlayer request failed. %s"), *ErrorStr);
	}

	DeleteFriendEntry(PendingFriendOp.LocalUserNum, PendingFriendOp.FriendId.ToString());
	TriggerOnUnblockedPlayerCompleteDelegates(PendingFriendOp.LocalUserNum, bSuccess, PendingFriendOp.FriendId, PendingFriendOp.ListName, ErrorStr);
}

void FOnlineFriendsMcp::QueryBlockedPlayers_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineFriends.QueryBlockedPlayers"));

	FPendingUserRequest PendingOp = BlockedPlayerRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	bool bSuccess = false;
	FString ErrorStr;
	
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult) || (HttpResponse.IsValid() && HttpResponse->GetResponseCode() == 404))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(VeryVerbose, TEXT("QueryBlockedPlayers request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		if (HttpResponse->GetResponseCode() != 404)
		{
			TSharedPtr<FJsonObject> JsonObject;
			TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(TEXT("{\"blockedUsers\":") + ResponseStr + TEXT("}"));
			if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
			{
				TArray<TSharedPtr<FJsonValue>> JsonBlockedPlayers = JsonObject->GetArrayField(TEXT("blockedUsers"));

				TMap<FString, TSharedRef<FOnlineBlockedPlayerMcp>> BlockedPlayers = BlockedPlayersLists.FindOrAdd(PendingOp.UserId.ToString()).FindOrAdd(BlockedPlayersDefaultListName);
				BlockedPlayers.Empty(JsonBlockedPlayers.Num());

				for (const TSharedPtr<FJsonValue>& JsonBlockedPlayer : JsonBlockedPlayers)
				{
					TSharedRef<FOnlineBlockedPlayerMcp> BlockedPlayerEntry = MakeShared<FOnlineBlockedPlayerMcp>(JsonBlockedPlayer->AsString());
					BlockedPlayers.Add(JsonBlockedPlayer->AsString(), BlockedPlayerEntry);
				}

				UE_LOG_ONLINE(Verbose, TEXT("You have %d blocked players"), BlockedPlayers.Num());
				bSuccess = true;
			}
			else
			{
				ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
			}
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("QueryBlockedPlayers request failed. %s"), *ErrorStr);
	}

	TriggerOnQueryBlockedPlayersCompleteDelegates(PendingOp.UserId, bSuccess, ErrorStr);
}

void FOnlineFriendsMcp::OnXmppLoginChanged(const FXmppUserJid& UserJid, EXmppLoginStatus::Type LoginStatus)
{
	if (LoginStatus != EXmppLoginStatus::LoggedIn) return;

	const FOnlineFriendsListMcp* FriendsList = FriendsLists.Find(UserJid.Id);
	if (!FriendsList) return;

	const TSharedPtr<IXmppConnection> XmppConnection = McpSubsystem->GetXmppConnection(FUniqueNetIdString(UserJid.Id));
	if (XmppConnection.IsValid() && XmppConnection->Presence().IsValid())
	{
		for (const TSharedRef<FOnlineFriendMcp>& Friend : FriendsList->Friends)
		{
			XmppConnection->Presence()->QueryPresence(*Friend->GetUserId()->ToString());
		}
	}
}

void FOnlineFriendsMcp::OnXmppMessageReceived(const TSharedRef<IXmppConnection>& Connection, const FXmppUserJid& UserJid, const TSharedRef<FXmppMessage>& XmppMessage)
{
	QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineFriendsMcp_OnXmppMessageReceived);

	if (XmppMessage->Type.StartsWith(TEXT("com.epicgames.friends")))
	{
		UE_LOG_ONLINE(Verbose, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
	}

	// Only process messages from the admin
	if (UserJid.Id != TEXT("xmpp-admin"))
	{
		return;
	}

	// Friend update notification
	if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.Friend"))
	{
		FOnlineFriendMcp FriendMcp(McpSubsystem);
		if (FriendMcp.FromJson(XmppMessage->Payload))
		{
			EInviteStatus::Type InviteStatus = FriendMcp.ToInviteStatus(FriendMcp.InviteStatus, FriendMcp.InviteDirection);
			if (InviteStatus == EInviteStatus::Accepted)
			{
				QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineFriendsMcp_OnXmppMessageReceived_OnInviteAccepted);
				TriggerOnInviteAcceptedDelegates(FUniqueNetIdString(Connection->GetUserJid().Id), *FriendMcp.UserId);

				if (Connection->Presence().IsValid())
				{
					Connection->Presence()->UpdatePresence(Connection->Presence()->GetPresence());
				}
			}
			else if (InviteStatus == EInviteStatus::PendingInbound)
			{
				QUICK_SCOPE_CYCLE_COUNTER(STAT_FOnlineFriendsMcp_OnXmppMessageReceived_OnInviteReceived);
				TriggerOnInviteReceivedDelegates(FUniqueNetIdString(Connection->GetUserJid().Id), *FriendMcp.UserId);
			}


			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				UpdateFriendEntry(LocalUserNum, *FriendMcp.GetUserId()->ToString(), FriendMcp, true);
				if (InviteStatus == EInviteStatus::Accepted)
				{
					TriggerOnFriendsChangeDelegates(LocalUserNum);
					if (Connection->Presence().IsValid())
					{
						Connection->Presence()->QueryPresence(*FriendMcp.GetUserId()->ToString());
					}
				}
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
	// Friend remove notification
	else if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.FriendRemoval"))
	{
		FOnlineFriendRemovalMcp FriendRemovalMcp;
		if (FriendRemovalMcp.FromJson(XmppMessage->Payload))
		{
			if (FriendRemovalMcp.Reason == TEXT("REJECTED"))
			{
				TriggerOnInviteRejectedDelegates(FUniqueNetIdString(Connection->GetUserJid().Id), *FriendRemovalMcp.UserId);
			}
			else if (FriendRemovalMcp.Reason == TEXT("DELETED"))
			{
				TriggerOnFriendRemovedDelegates(FUniqueNetIdString(Connection->GetUserJid().Id), *FriendRemovalMcp.UserId);
			}

			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				DeleteFriendEntry(LocalUserNum, FriendRemovalMcp.UserId->ToString());
				TriggerOnFriendsChangeDelegates(LocalUserNum);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlinePresenceMcp::OnXmppPresenceReceived Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
	// Blocklist entry add
	else if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.BlockListEntryAdded"))
	{
		FOnlineBlockedPlayerAddMcp BlockedPlayerAddMcp;
		if (BlockedPlayerAddMcp.FromJson(XmppMessage->Payload))
		{
			auto PlayerBlockList = BlockedPlayersLists.FindOrAdd(Connection->GetUserJid().Id).FindOrAdd(BlockedPlayersDefaultListName);
			if (!PlayerBlockList.Contains(BlockedPlayerAddMcp.UserId->ToString()))
			{
				PlayerBlockList.Add(BlockedPlayerAddMcp.UserId->ToString(), MakeShared<FOnlineBlockedPlayerMcp>(BlockedPlayerAddMcp.UserId->ToString()));
			}

			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				TriggerOnBlockListChangeDelegates(LocalUserNum, BlockedPlayersDefaultListName);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived FOnlineBlockedPlayerAddMcp Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
	// Blocklist entry remove
	else if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.BlockListEntryRemoved"))
	{
		FOnlineBlockedPlayerRemoveMcp BlockedPlayerRemoveMcp;
		if (BlockedPlayerRemoveMcp.FromJson(XmppMessage->Payload))
		{
			BlockedPlayersLists.FindOrAdd(Connection->GetUserJid().Id).FindOrAdd(BlockedPlayersDefaultListName).Remove(BlockedPlayerRemoveMcp.UserId->ToString());

			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				TriggerOnBlockListChangeDelegates(LocalUserNum, BlockedPlayersDefaultListName);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived FOnlineBlockedPlayerRemoveMcp Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
	// Blocklist full update
	else if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.BlockListDTO"))
	{
		FOnlineBlockedPlayerListUpdateMcp BlockListUpdateMcp;
		if (BlockListUpdateMcp.FromJson(XmppMessage->Payload))
		{
			auto PlayerBlockList = BlockedPlayersLists.FindOrAdd(Connection->GetUserJid().Id).FindOrAdd(BlockedPlayersDefaultListName);
			PlayerBlockList.Empty();
			for (const FString& BlockedUserId : BlockListUpdateMcp.BlockedUsers)
			{
				PlayerBlockList.Add(BlockedUserId, MakeShared<FOnlineBlockedPlayerMcp>(BlockedUserId));
			}
			UE_LOG_ONLINE(Verbose, TEXT("You have %d blocked players"), PlayerBlockList.Num());

			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				TriggerOnBlockListChangeDelegates(LocalUserNum, BlockedPlayersDefaultListName);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived FOnlineBlockedPlayerListUpdateMcp Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
	// Clear blocklist
	else if (XmppMessage->Type == TEXT("com.epicgames.friends.core.apiobjects.BlockListReset"))
	{
		FOnlineBlockedPlayerListResetMcp BlockListResetMcp;
		if (BlockListResetMcp.FromJson(XmppMessage->Payload))
		{
			BlockedPlayersLists.FindOrAdd(Connection->GetUserJid().Id).FindOrAdd(BlockedPlayersDefaultListName).Empty();
			UE_LOG_ONLINE(Verbose, TEXT("Block list cleared by XMPP notification"));

			int LocalUserNum;
			if (McpSubsystem->GetMcpIdentityService()->GetLocalUserIdx(FUniqueNetIdString(Connection->GetUserJid().Id), LocalUserNum))
			{
				TriggerOnBlockListChangeDelegates(LocalUserNum, BlockedPlayersDefaultListName);
			}
		}
		else
		{
			UE_LOG_ONLINE(Warning, TEXT("FOnlineFriendsMcp::OnXmppMessageReceived FOnlineBlockedPlayerListResetMcp Error parsing payload user=%s from=%s [%s] [%s]"), *Connection->GetUserJid().GetFullPath(), *UserJid.GetFullPath(), *XmppMessage->Type, *XmppMessage->Payload);
		}
	}
}
