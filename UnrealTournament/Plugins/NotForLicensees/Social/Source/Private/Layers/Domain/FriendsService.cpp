// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsService.h"

#include "OSSScheduler.h"
#include "FriendRecentPlayerItems.h"
#include "FriendBlockedPlayerItem.h"
#include "ChatNotificationService.h"
#include "FriendsAndChatAnalytics.h"
#include "FriendFriendItem.h"
#include "WebImageService.h"
#include "FriendImportPlayerItem.h"

namespace EFriendsAndManagerState
{
	enum Type
	{
		Idle,
		RequestingFriendsList,
		RequestFriendsListRefresh,
		RequestingRecentPlayersIDs,
		RequestingBlockedPlayersIDs,
		RequestRecentPlayersListRefresh,
		RequestBlockedPlayersListRefresh,
		ProcessFriendsList,
		RequestingFriendName,
		RequestingImportableFriendNames,
		DeletingFriends,
		BlockingPlayer,
		UnblockingPlayer,
		AcceptingFriendRequest,
		OffLine,
	};
};

#define LOCTEXT_NAMESPACE ""

class FFriendsServiceImpl :
	public FFriendsService
{
public:
	virtual void Login() override
	{
		Logout();

		OnQueryRecentPlayersCompleteDelegate = FOnQueryRecentPlayersCompleteDelegate::CreateRaw(this, &FFriendsServiceImpl::OnQueryRecentPlayersComplete);
		OnQueryBlockedPlayersCompleteDelegate = FOnQueryBlockedPlayersCompleteDelegate::CreateRaw(this, &FFriendsServiceImpl::OnQueryBlockedPlayersComplete);
		OnFriendsListChangedDelegate = FOnFriendsChangeDelegate::CreateSP(this, &FFriendsServiceImpl::OnFriendsListChanged);
		OnDeleteFriendCompleteDelegate = FOnDeleteFriendCompleteDelegate::CreateSP(this, &FFriendsServiceImpl::OnDeleteFriendComplete);
		OnQueryUserIdMappingCompleteDelegate = IOnlineUser::FOnQueryUserMappingComplete::CreateSP(this, &FFriendsServiceImpl::OnQueryUserIdMappingComplete);
		OnQueryUserInfoCompleteDelegate = FOnQueryUserInfoCompleteDelegate::CreateSP(this, &FFriendsServiceImpl::OnQueryUserInfoComplete);
		OnFriendInviteReceivedDelegate = FOnInviteReceivedDelegate::CreateSP(this, &FFriendsServiceImpl::OnFriendInviteReceived);
		OnFriendRemovedDelegate = FOnFriendRemovedDelegate::CreateSP(this, &FFriendsServiceImpl::OnFriendRemoved);
		OnBlockedPlayerCompleteDelegate = FOnBlockedPlayerCompleteDelegate::CreateSP(this, &FFriendsServiceImpl::OnBlockedPlayerComplete);
		OnUnblockedPlayerCompleteDelegate = FOnUnblockedPlayerCompleteDelegate::CreateSP(this, &FFriendsServiceImpl::OnUnblockedPlayerComplete);
		OnOnBlockListChangeDelegate = FOnBlockListChangeDelegate::CreateSP(this, &FFriendsServiceImpl::OnBlockListChange);
		OnFriendInviteRejectedDelegate = FOnInviteRejectedDelegate::CreateSP(this, &FFriendsServiceImpl::OnInviteRejected);
		OnFriendInviteAcceptedDelegate = FOnInviteAcceptedDelegate::CreateSP(this, &FFriendsServiceImpl::OnInviteAccepted);
		OnFriendInviteResponseDelegate = IChatNotificationService::FOnNotificationResponseDelegate::CreateSP(this, &FFriendsServiceImpl::OnHandleFriendInviteResponse);
		OnPresenceReceivedCompleteDelegate = FOnPresenceReceivedDelegate::CreateSP(this, &FFriendsServiceImpl::OnPresenceReceived);
		OnDestroySessionCompleteDelegate = FOnDestroySessionCompleteDelegate::CreateSP(this, &FFriendsServiceImpl::OnGameDestroyed);
		OnPartyMemberExitedDelegate = FOnPartyMemberExitedDelegate::CreateSP(this, &FFriendsServiceImpl::OnPartyMemberExited);
		OnQueryExternalIdMappingsCompleteDelegate = IOnlineUser::FOnQueryExternalIdMappingsComplete::CreateSP(this, &FFriendsServiceImpl::OnQueryExternalIdMappingsComplete);

		OnRequestOSSAcceptedDelegate = FOSSScheduler::FOnRequestOSSAccepted::CreateSP(this, &FFriendsServiceImpl::OnRequestOSSAccepted);

		OnQueryRecentPlayersCompleteDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnQueryRecentPlayersCompleteDelegate_Handle(OnQueryRecentPlayersCompleteDelegate);
		OnBlockedPlayerListCompleteDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnQueryBlockedPlayersCompleteDelegate_Handle(OnQueryBlockedPlayersCompleteDelegate);
		OnFriendsListChangedDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnFriendsChangeDelegate_Handle(LocalControllerIndex, OnFriendsListChangedDelegate);
		OnFriendInviteReceivedDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnInviteReceivedDelegate_Handle(OnFriendInviteReceivedDelegate);
		OnFriendRemovedDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnFriendRemovedDelegate_Handle(OnFriendRemovedDelegate);
		OnPlayerBlockedCompleteDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnBlockedPlayerCompleteDelegate_Handle(LocalControllerIndex, OnBlockedPlayerCompleteDelegate);
		OnPlayerUnblockedCompleteDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnUnblockedPlayerCompleteDelegate_Handle(LocalControllerIndex, OnUnblockedPlayerCompleteDelegate);
		OnOnBlockListChangeDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnBlockListChangeDelegate_Handle(LocalControllerIndex, OnOnBlockListChangeDelegate);
		OnFriendInviteRejectedDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnInviteRejectedDelegate_Handle(OnFriendInviteRejectedDelegate);
		OnFriendInviteAcceptedDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnInviteAcceptedDelegate_Handle(OnFriendInviteAcceptedDelegate);
		OnDeleteFriendCompleteDelegateHandle = OSSScheduler->GetFriendsInterface()->AddOnDeleteFriendCompleteDelegate_Handle(LocalControllerIndex, OnDeleteFriendCompleteDelegate);
		OnQueryUserInfoCompleteDelegateHandle = OSSScheduler->GetUserInterface()->AddOnQueryUserInfoCompleteDelegate_Handle(LocalControllerIndex, OnQueryUserInfoCompleteDelegate);
		OnPresenceReceivedCompleteDelegateHandle = OSSScheduler->GetPresenceInterface()->AddOnPresenceReceivedDelegate_Handle(OnPresenceReceivedCompleteDelegate);
		OnDestroySessionCompleteDelegateHandle = OSSScheduler->GetSessionInterface()->AddOnDestroySessionCompleteDelegate_Handle(OnDestroySessionCompleteDelegate);
		OnPartyMemberExitedDelegateHandle = OSSScheduler->GetPartyInterface()->AddOnPartyMemberExitedDelegate_Handle(OnPartyMemberExitedDelegate);

		FriendsList.Empty();
		PendingFriendsList.Empty();

		ManagerState = EFriendsAndManagerState::Idle;
		RequestListRefresh();
		RequestBlockedPlayersListRefresh();
		RequestRecentPlayersListRefresh();
	}

	virtual void Logout() override
	{
		if (OSSScheduler.IsValid())
		{
			IOnlineFriendsPtr OnlineFriendsInterface = OSSScheduler->GetFriendsInterface();
			if (OnlineFriendsInterface.IsValid())
			{
				OnlineFriendsInterface->ClearOnQueryRecentPlayersCompleteDelegate_Handle(OnQueryRecentPlayersCompleteDelegateHandle);
				OnlineFriendsInterface->ClearOnFriendsChangeDelegate_Handle(LocalControllerIndex, OnFriendsListChangedDelegateHandle);
				OnlineFriendsInterface->ClearOnInviteReceivedDelegate_Handle(OnFriendInviteReceivedDelegateHandle);
				OnlineFriendsInterface->ClearOnFriendRemovedDelegate_Handle(OnFriendRemovedDelegateHandle);
				OnlineFriendsInterface->ClearOnInviteRejectedDelegate_Handle(OnFriendInviteRejectedDelegateHandle);
				OnlineFriendsInterface->ClearOnInviteAcceptedDelegate_Handle(OnFriendInviteAcceptedDelegateHandle);
				OnlineFriendsInterface->ClearOnDeleteFriendCompleteDelegate_Handle(LocalControllerIndex, OnDeleteFriendCompleteDelegateHandle);
				OnlineFriendsInterface->ClearOnBlockedPlayerCompleteDelegate_Handle(LocalControllerIndex, OnPlayerBlockedCompleteDelegateHandle);
				OnlineFriendsInterface->ClearOnUnblockedPlayerCompleteDelegate_Handle(LocalControllerIndex, OnPlayerUnblockedCompleteDelegateHandle);
				OnlineFriendsInterface->ClearOnBlockListChangeDelegate_Handle(LocalControllerIndex, OnOnBlockListChangeDelegateHandle);
				OnlineFriendsInterface->ClearOnQueryBlockedPlayersCompleteDelegate_Handle(OnBlockedPlayerListCompleteDelegateHandle);
			}
			if (OSSScheduler->GetPresenceInterface().IsValid())
			{
				OSSScheduler->GetPresenceInterface()->ClearOnPresenceReceivedDelegate_Handle(OnPresenceReceivedCompleteDelegateHandle);
			}
			if (OSSScheduler->GetUserInterface().IsValid())
			{
				OSSScheduler->GetUserInterface()->ClearOnQueryUserInfoCompleteDelegate_Handle(LocalControllerIndex, OnQueryUserInfoCompleteDelegateHandle);
			}
			if (OSSScheduler->GetSessionInterface().IsValid())
			{
				OSSScheduler->GetSessionInterface()->ClearOnDestroySessionCompleteDelegate_Handle(OnDestroySessionCompleteDelegateHandle);
			}
			if (OSSScheduler->GetPartyInterface().IsValid())
			{
				OSSScheduler->GetPartyInterface()->ClearOnPartyMemberExitedDelegate_Handle(OnPartyMemberExitedDelegateHandle);
			}
		}
		FilteredFriendsList.Empty();
		PendingOutgoingDeleteFriendRequests.Empty();
		PendingOutgoingAcceptFriendRequests.Empty();
		bRequiresListRefresh = false;
	}

private:
	virtual void RequestFriendByName(const FText& FriendName, bool bFoundExternal) override
	{
		if (!FriendName.IsEmpty())
		{
			FriendByNameRequests.AddUnique(FFriendNameRequest(FriendName.ToString(), bFoundExternal));
			RequestFriendRequestRefresh();
		}
	}

	virtual void RequestFriendById(const TSharedRef<const FUniqueNetId>& FriendId, const FString& DisplayName) override
	{
		if (!OSSScheduler->GetUserInterface().IsValid())
		{
			UE_LOG(LogOnline, Warning, TEXT("Failed to request friend by online user because user interface is not valid"));
			return;
		}

		EFindFriendResult::Type FindFriendResult = EFindFriendResult::NotFound;

		TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
		TSharedPtr<IFriendItem> ExistingFriend = FindUser(FriendId);
		if (ExistingFriend.IsValid())
		{
			if (ExistingFriend->GetInviteStatus() == EInviteStatus::Accepted)
			{
				OnAddToast().Broadcast(LOCTEXT("FriendRequestAlreadyFriends", "Already friends"));
				FindFriendResult = EFindFriendResult::AlreadyFriends;
			}
			else
			{
				OnAddToast().Broadcast(LOCTEXT("FriendRequestAlreadyRequested", "Friend already requested"));
				FindFriendResult = EFindFriendResult::FriendsPending;
			}
		}
		else if (LocalUserId.IsValid() && FriendId == LocalUserId)
		{
			OnAddToast().Broadcast(LOCTEXT("FriendRequestCantFriendSelf", "Can't friend yourself"));
			FindFriendResult = EFindFriendResult::AddingSelfFail;
		}
		else
		{
			FindFriendResult = EFindFriendResult::Success;
		}

		bool bRecentPlayer = false;
		if (FindFriendResult == EFindFriendResult::Success)
		{
			bRecentPlayer = FindRecentPlayer(*FriendId).IsValid();
		}

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_AddFriend(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex),
			                                                  DisplayName,
			                                                  *FriendId,
			                                                  FindFriendResult,
			                                                  bRecentPlayer);
		}

		FOnSendInviteComplete Delegate = FOnSendInviteComplete::CreateSP(this, &FFriendsServiceImpl::OnSendInviteByOnlineUserComplete);
		OSSScheduler->GetFriendsInterface()->SendInvite(LocalControllerIndex, *FriendId, EFriendsLists::ToString(EFriendsLists::Default), Delegate);
		OnAddToast().Broadcast(LOCTEXT("FriendRequestSent", "Request Sent"));

		NotificationService->SendFriendInviteSentNotification(DisplayName);
	}

	virtual void AddRecentPlayerNamespace(const FString& Namespace) override
	{
		RecentPlayersNamespaces.AddUnique(Namespace);
	}

	virtual int32 GetFilteredFriendsList(TArray<TSharedPtr<IFriendItem>>& OutFriendsList) override
	{
		OutFriendsList = FilteredFriendsList;
		return OutFriendsList.Num();
	}

	TSharedPtr<const FUniqueNetId> FindUserID(const FString& InUsername)
	{
		for (int32 Index = 0; Index < FriendsList.Num(); Index++)
		{
			if (FriendsList[Index]->GetOnlineUser()->GetDisplayName() == InUsername)
			{
				return FriendsList[Index]->GetUniqueID();
			}
		}
		return nullptr;
	}

	virtual TSharedPtr<IFriendItem> FindUser(const FUniqueNetId& InUserID) override
	{
		for (const auto& Friend : FriendsList)
		{
			if (Friend->GetUniqueID().Get() == InUserID)
			{
				return Friend;
			}
		}

		return nullptr;
	}

	virtual TSharedPtr<const FUniqueNetId> CreateUniquePlayerId(const FString InUserID) override
	{
		return OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(InUserID);
	}

	virtual TSharedPtr<IFriendItem> FindUser(const TSharedRef<const FUniqueNetId>& InUserID) override
	{
		return FindUser(InUserID.Get());
	}

	virtual void QueryImportableFriends()
	{
		if (IOnlineSubsystem* ExternalSubSystem = OSSScheduler->GetExternalOSS())
		{
			if (ExternalSubSystem->GetFriendsInterface().IsValid() &&
				ExternalSubSystem->GetIdentityInterface().IsValid())
			{
				FOnReadFriendsListComplete OnReadFriendsListCompleteExternalDelegate = FOnReadFriendsListComplete::CreateSP(this, &FFriendsServiceImpl::OnReadFriendslistCompleteExternal, ExternalSubSystem);

				if (ExternalSubSystem->GetFriendsInterface()->ReadFriendsList(LocalControllerIndex, EFriendsLists::ToString(EFriendsLists::Default), OnReadFriendsListCompleteExternalDelegate)) {}
				else
				{
					UE_LOG(LogOnline, Warning, TEXT("Unable to load importable friends: Read friends list call failed"));
				}
			}
			else
			{
				UE_LOG(LogOnline, Warning, TEXT("Unable to load importable friends: Online subsystem missing friends interface or identity interface"));
			}
		}
	}

	void OnReadFriendslistCompleteExternal(int32 LocalUserNum, bool bWasSuccessful, const FString& ListName, const FString& ErrorStr, IOnlineSubsystem* ExternalSubSystem)
	{
		if (bWasSuccessful)
		{
			IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
			if (UserInterface.IsValid())
			{
				TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (UserId.IsValid())
				{
					TArray<TSharedRef<FOnlineFriend>> ExternalFriendsList;
					if (ExternalSubSystem->GetFriendsInterface()->GetFriendsList(LocalUserNum, ListName, ExternalFriendsList) &&
						ExternalFriendsList.Num() > 0)
					{
						TArray<FString> ExternalNames;
						ExternalNames.Reserve(ExternalFriendsList.Num());
						for (const TSharedRef<FOnlineFriend>& Friend : ExternalFriendsList)
						{
							FString ExternalName = Friend->GetDisplayName();
							if (!ExternalName.IsEmpty())
							{
								ExternalNames.Add(ExternalName);
							}
						}

						FExternalIdQueryOptions QueryOptions;
						QueryOptions.bLookupByDisplayName = true;
						QueryOptions.AuthType = ExternalSubSystem->GetIdentityInterface()->GetAuthType();
						if (!UserInterface->QueryExternalIdMappings(*UserId, QueryOptions, ExternalNames, OnQueryExternalIdMappingsCompleteDelegate))
						{
							UE_LOG(LogOnline, Warning, TEXT("Unable to load importable friends: Failed to query external id mappings"));
						}
					}
				}
			}
		}
		else
		{
			UE_LOG(LogOnline, Warning, TEXT("Unable to load importable friends: Read friends list failed with error %s"), *ErrorStr);
		}
	}

	void OnQueryExternalIdMappingsComplete(bool bWasSuccessful, const FUniqueNetId& LocalUserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const FString& Error)
	{
		if (bWasSuccessful)
		{
			auto& ImportableIds = QueryImportableUserIds.FindOrAdd(QueryOptions.AuthType);
			ImportableIds.Reserve(ImportableIds.Num() + ExternalIds.Num());
			for (auto ExternalId : ExternalIds)
			{
				const TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetUserInterface()->GetExternalIdMapping(QueryOptions, ExternalId);
				if (UserId.IsValid())
				{
					ImportableIds.AddUnique(UserId.ToSharedRef());
				}
			}
			if (ImportableIds.Num() > 0)
			{
				RequestImportableFriendQuery();
			}
			else
			{
				QueryImportableUserIds.Remove(QueryOptions.AuthType);
			}
		}
		else
		{
			UE_LOG(LogOnline, Warning, TEXT("Unable to load importable friends: Query external id mappings failed with error %s"), *Error);
		}
	}

	virtual void QueryUserByExternalName(const FText& ExternalName, const FOnQueryUserByExternalNameComplete& CompletionDelegate) override
	{
		bool bPending = false;
		if (ensure(!ExternalName.IsEmpty()))
		{
			if (OSSScheduler->GetExternalOSS() != nullptr &&
				OSSScheduler->GetExternalOSS()->GetUserInterface().IsValid() &&
				OSSScheduler->GetExternalOSS()->GetIdentityInterface().IsValid())
			{
				TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetExternalOSS()->GetIdentityInterface()->GetUniquePlayerId(LocalControllerIndex);
				if (LocalUserId.IsValid())
				{
					bPending = true;
					OSSScheduler->GetExternalOSS()->GetUserInterface()->QueryUserIdMapping(
						*LocalUserId,
						ExternalName.ToString(),
						IOnlineUser::FOnQueryUserMappingComplete::CreateSP(this, &FFriendsServiceImpl::QueryUserByExternalName_OnQueryUserMappingComplete, CompletionDelegate)
					);
				}
				else
				{
					UE_LOG(LogOnline, Warning, TEXT("QueryUserByExternalName failed. No logged in exernal user."));
				}
			}
		}
		if (!bPending)
		{
			CompletionDelegate.ExecuteIfBound(ExternalName, false, false, nullptr);
		}
	}

	void QueryUserByExternalName_OnQueryUserMappingComplete(bool bWasSuccessful, const FUniqueNetId& ExternalLocalUserId, const FString& ExternalName, const FUniqueNetId& ExternalFoundUserId, const FString& Error, FOnQueryUserByExternalNameComplete CompletionDelegate)
	{
		bool bPending = false;
		if (bWasSuccessful)
		{
			if (OSSScheduler->GetOnlineIdentity().IsValid() &&
				OSSScheduler->GetUserInterface().IsValid() &&
				OSSScheduler->GetExternalOSS() != nullptr &&
				OSSScheduler->GetExternalOSS()->GetIdentityInterface().IsValid())
			{
				TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (LocalUserId.IsValid())
				{
					TArray<FString> ExternalIds;
					ExternalIds.Add(ExternalName);

					bPending = true;
					FExternalIdQueryOptions QueryOptions;
					QueryOptions.bLookupByDisplayName = true;
					QueryOptions.AuthType = OSSScheduler->GetExternalOSS()->GetIdentityInterface()->GetAuthType();
					OSSScheduler->GetUserInterface()->QueryExternalIdMappings(
						*LocalUserId,
						QueryOptions,
						ExternalIds,
						IOnlineUser::FOnQueryExternalIdMappingsComplete::CreateSP(this, &FFriendsServiceImpl::QueryUserByExternalName_OnQueryExternalIdMappingsComplete, ExternalName, CompletionDelegate)
					);
				}
				else
				{
					UE_LOG(LogOnline, Warning, TEXT("QueryUserByExternalName failed. No logged in user."));
				}
			}
		}
		if (!bPending)
		{
			CompletionDelegate.ExecuteIfBound(FText::FromString(ExternalName), false, false, nullptr);
		}
	}

	void QueryUserByExternalName_OnQueryExternalIdMappingsComplete(bool bWasSuccessful, const FUniqueNetId& UserId, const FExternalIdQueryOptions& QueryOptions, const TArray<FString>& ExternalIds, const FString& Error, const FString ExternalName, FOnQueryUserByExternalNameComplete CompletionDelegate)
	{
		TSharedPtr<const FUniqueNetId> UserIdMapped;

		if (bWasSuccessful)
		{
			for (auto ExternalId : ExternalIds)
			{
				UserIdMapped = OSSScheduler->GetUserInterface()->GetExternalIdMapping(QueryOptions, ExternalId);
				if (UserIdMapped.IsValid())
				{
					break;
				}
			}
		}

		CompletionDelegate.ExecuteIfBound(FText::FromString(ExternalName), true, UserIdMapped.IsValid(), UserIdMapped);
	}

	virtual TSharedPtr<IFriendItem> FindRecentPlayer(const FUniqueNetId& InUserID) override
	{
		for (const auto& Friend : RecentPlayersList)
		{
			if (Friend->GetUniqueID().Get() == InUserID)
			{
				return Friend;
			}
		}

		return nullptr;
	}

	virtual TSharedPtr<IFriendItem> FindBlockedPlayer(const FUniqueNetId& InUserID) override
	{
		for (const auto& Friend : BlockedPlayersList)
		{
			if (Friend->GetUniqueID().Get() == InUserID)
			{
				return Friend;
			}
		}

		return nullptr;
	}

	virtual void AcceptFriend(TSharedPtr<IFriendItem> FriendItem) override
	{
		PendingOutgoingAcceptFriendRequests.Add(FriendItem->GetOnlineUser()->GetUserId()->ToString());
		FriendItem->SetPendingAccept();
		NotificationService->OnNotificationsAvailable().Broadcast(false);
		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_FriendRequestAccepted(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem);
		}
		RequestFriendAcceptRefresh();
	}

	virtual void DeleteFriend(TSharedPtr<IFriendItem> FriendItem, EFriendActionType::Type Reason) override
	{
		TSharedRef<const FUniqueNetId> UserID = FriendItem->GetOnlineFriend()->GetUserId();
		NotifiedRequest.Remove(UserID);
		PendingOutgoingDeleteFriendRequests.Add(UserID.Get().ToString());
		FriendsList.Remove(FriendItem);
		FriendItem->SetPendingDelete();
		RefreshList();
		NotificationService->OnNotificationsAvailable().Broadcast(false);

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_FriendRemoved(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem, EFriendActionType::ToAnalyticString(Reason));
		}
		RequestFriendDeleteRefresh();
	}

	virtual void BlockPlayer(TSharedPtr<IFriendItem> FriendItem) override
	{
		TSharedRef<const FUniqueNetId> UserID = FriendItem->GetUniqueID();
		PendingOutgoingBlockPlayerRequests.Add(UserID.Get().ToString());
		FriendsList.Remove(FriendItem);
		FriendItem->SetPendingDelete();
		RefreshList();
		NotificationService->OnNotificationsAvailable().Broadcast(false);

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_PlayerBlocked(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem);
		}
		RequestBlockPlayerRefresh();

		if (FriendItem->GetListType() == EFriendsDisplayLists::RecentPlayersDisplay)
		{
			RequestRecentPlayersListRefresh();
		}
	}

	virtual void UnblockPlayer(TSharedPtr<IFriendItem> FriendItem) override
	{
		TSharedRef<const FUniqueNetId> UserID = FriendItem->GetOnlineUser()->GetUserId();
		PendingOutgoingUnblockPlayerRequests.Add(UserID.Get().ToString());
		BlockedPlayersList.Remove(FriendItem);

		RefreshList();
		NotificationService->OnNotificationsAvailable().Broadcast(false);

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_PlayerUnblocked(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem);
		}

		RequestPlayerUnblockRefresh();
	}

	virtual bool IsPlayerBlocked(const TSharedRef<const FUniqueNetId>& UserId) override
	{
		for (const auto& BlockedPlayer : BlockedPlayersList)
		{
			if (*BlockedPlayer->GetUniqueID() == *UserId)
			{
				return true;
			}
		}
		return false;
	}

	virtual void MutePlayer(const TSharedRef<const FUniqueNetId>& UserId) override
	{
		MuteList.AddUnique(UserId.Get().ToString());
	}

	virtual void UnmutePlayer(const TSharedRef<const FUniqueNetId>& UserId) override
	{
		MuteList.Remove(UserId.Get().ToString());
	}

	virtual bool IsPlayerMuted(const TSharedRef<const FUniqueNetId>& UserId) override
	{
		return MuteList.Contains(UserId.Get().ToString());
	}

	virtual void UnMuteAll() override
	{
		MuteList.Empty();
	}

	virtual TArray<TSharedPtr<IFriendItem>>& GetRecentPlayerList() override
	{
		return RecentPlayersList;
	}

	virtual TArray<TSharedPtr<IFriendItem>>& GetBlockedPlayerList() override
	{
		return BlockedPlayersList;
	}

	virtual TArray<TSharedPtr<IFriendItem>>& GetExternalPlayerList() override
	{
		return ExternalPlayersList;
	}

	int32 GetFilteredOutgoingFriendsList(TArray<TSharedPtr<IFriendItem>>& OutFriendsList)
	{
		OutFriendsList = FilteredOutgoingList;
		return OutFriendsList.Num();
	}

	virtual FString GetUserAppId() const override
	{
		return OSSScheduler->GetUserAppId();
	}

	virtual FString GetSystemAppId() const override
	{
		return OSSScheduler->GetSystemAppId();
	}

	virtual EOnlinePresenceState::Type GetOnlineStatus() override
	{
		return OSSScheduler->GetOnlineStatus();
	}

	virtual void SetUserIsOnline(EOnlinePresenceState::Type OnlineState) override
	{
		return OSSScheduler->SetUserIsOnline(OnlineState);
	}

	virtual bool IsFriendInSameSession(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->IsFriendInSameSession(FriendItem);
	}

	virtual bool IsFriendInSameParty(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->IsFriendInSameParty(FriendItem);
	}

	virtual bool IsChatAllowed(const FUniqueNetId& RecipientId) const override
	{
		return OSSScheduler->IsChatAllowed(RecipientId);
	}

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->GetPartyJoinInfo(FriendItem);
	}

	virtual FString GetUserNickname() const override
	{
		FString Result;
		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid())
		{
			TSharedPtr<FOnlineUserPresence> Presence;
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (UserId.IsValid())
			{
				Result = OSSScheduler->GetOnlineIdentity()->GetPlayerNickname(*UserId);
			}
		}
		return Result;
	}

	void RequestListRefresh()
	{
		if (!bRequiresListRefresh)
		{
			bRequiresListRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestRecentPlayersListRefresh()
	{
		if (!bRequiresRecentPlayersRefresh)
		{
			bRequiresRecentPlayersRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestFriendRequestRefresh()
	{
		if (!bRequiresRequestFriendRefresh)
		{
			bRequiresRequestFriendRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestImportableFriendQuery()
	{
		if (!bRequiresImportableFriendQuery)
		{
			bRequiresImportableFriendQuery = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestFriendDeleteRefresh()
	{
		if (!bRequiresDeleteFriendRefresh)
		{
			bRequiresDeleteFriendRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestBlockPlayerRefresh()
	{
		if (!bRequiresBlockPlayerRefresh)
		{
			bRequiresBlockPlayerRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestBlockedPlayersListUserInfoRefresh()
	{
		if (!bRequestBlockedPlayersListUserInfoRefresh && !bRequiresBlockPlayerRefresh)
		{
			bRequestBlockedPlayersListUserInfoRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestPlayerUnblockRefresh()
	{
		if (!bRequiresUnblockPlayerRefresh)
		{
			bRequiresUnblockPlayerRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestBlockedPlayersListRefresh()
	{
		if (!bRequiresBlockedPlayerListRefresh)
		{
			bRequiresBlockedPlayerListRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void RequestFriendAcceptRefresh()
	{
		if (!bRequiresAcceptFriendRefresh)
		{
			bRequiresAcceptFriendRefresh = true;
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void OnReadFriendsListComplete(int32 LocalPlayer, bool bWasSuccessful, const FString& ListName, const FString& ErrorStr)
	{
		PreProcessList(ListName);
	}

	void OnQueryRecentPlayersComplete(const FUniqueNetId& UserId, const FString& Namespace, bool bWasSuccessful, const FString& ErrorStr)
	{
		bool bFoundAllIds = true;

		FString RecentPlayersNamespace = PendingRecentPlayersQueries.Num() > 0 ? PendingRecentPlayersQueries.Pop() : FString();
		if (!RecentPlayersNamespace.IsEmpty())
		{
			OSSScheduler->GetFriendsInterface()->QueryRecentPlayers(UserId, RecentPlayersNamespace);
		}
		else
		{
			RecentPlayersList.Empty();
			TArray<TSharedRef<FOnlineRecentPlayer>> Players;
			if (OSSScheduler->GetFriendsInterface()->GetRecentPlayers(UserId, FString(), Players))
			{
				TArray<TSharedRef<const FUniqueNetId>> QueryUserIds;
				for (const auto& RecentPlayer : Players)
				{
					if (RecentPlayer->GetDisplayName().IsEmpty())
					{
						QueryUserIds.Add(RecentPlayer->GetUserId());
					}
					else
					{
						RecentPlayersList.Add(MakeShareable(new FFriendRecentPlayerItem(RecentPlayer)));
					}
				}

				if (QueryUserIds.Num())
				{
					check(OSSScheduler->GetUserInterface().IsValid());
					IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
					UserInterface->QueryUserInfo(LocalControllerIndex, QueryUserIds);
					bFoundAllIds = false;
				}
				else
				{
					OnFriendsListUpdated().Broadcast();
				}
			}

			if (bFoundAllIds)
			{
				SetState(EFriendsAndManagerState::Idle);
			}
		}
	}

	void OnQueryBlockedPlayersComplete(const FUniqueNetId& UserId, bool bWasSuccessful, const FString& ErrorStr)
	{
		bool bFoundAllIds = true;

		BlockedPlayersList.Empty();
		TArray<TSharedRef<FOnlineBlockedPlayer>> Players;
		if (OSSScheduler->GetFriendsInterface()->GetBlockedPlayers(UserId, Players))
		{
			TArray<TSharedRef<const FUniqueNetId>> QueryUserIds;
			for (const auto& BlockedPlayer : Players)
			{
				TSharedPtr<FOnlineUser> OnlineUser = OSSScheduler->GetUserInterface()->GetUserInfo(LocalControllerIndex, *BlockedPlayer->GetUserId());
				if (OnlineUser.IsValid())
				{
					TSharedRef<FFriendBlockedPlayerItem> BlockedPlayerItem = MakeShareable(new FFriendBlockedPlayerItem(BlockedPlayer));
					BlockedPlayerItem->SetOnlineUser(OnlineUser);
					BlockedPlayersList.Add(BlockedPlayerItem);
				}
				else
				{
					QueryUserIds.Add(BlockedPlayer->GetUserId());
				}
			}

			if (QueryUserIds.Num())
			{
				check(OSSScheduler->GetUserInterface().IsValid());
				IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
				UserInterface->QueryUserInfo(LocalControllerIndex, QueryUserIds);
				bFoundAllIds = false;
			}
			else
			{
				OnFriendsListUpdated().Broadcast();
			}
		}

		if (bFoundAllIds)
		{
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	void PreProcessList(const FString& ListName)
	{
		TArray<TSharedRef<FOnlineFriend>> Friends;
		bool bReadyToChangeState = true;

		if (OSSScheduler.IsValid() && OSSScheduler->IsLoggedIn() && OSSScheduler->GetFriendsInterface()->GetFriendsList(LocalControllerIndex, ListName, Friends))
		{
			TArray<TSharedRef<const FUniqueNetId>> QueryUserIds;
			if (Friends.Num() > 0)
			{
				for (const auto& Friend : Friends)
				{
					TSharedPtr<IFriendItem> ExistingFriend = FindUser(Friend->GetUserId().Get());
					if (ExistingFriend.IsValid())
					{
						if (Friend->GetInviteStatus() != ExistingFriend->GetOnlineFriend()->GetInviteStatus() || (ExistingFriend->IsPendingAccepted() && Friend->GetInviteStatus() == EInviteStatus::Accepted))
						{
							ExistingFriend->SetOnlineFriend(Friend);
						}
						PendingFriendsList.AddUnique(ExistingFriend);
					}
					else
					{
						QueryUserIds.Add(Friend->GetUserId());
					}
				}
			}

			check(OSSScheduler->GetUserInterface().IsValid());
			IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();

			if (QueryUserIds.Num() > 0)
			{
				UserInterface->QueryUserInfo(LocalControllerIndex, QueryUserIds);
				bReadyToChangeState = false;
			}
		}
		else
		{
			UE_LOG(LogOnline, Warning, TEXT("Failed to obtain Friends List %s"), *ListName);
		}

		if (bReadyToChangeState)
		{
			SetState(EFriendsAndManagerState::ProcessFriendsList);
		}
	}

	void OnQueryUserInfoComplete(int32 LocalPlayer, bool bWasSuccessful, const TArray<TSharedRef<const FUniqueNetId>>& UserIds, const FString& ErrorStr)
	{
		if (ManagerState == EFriendsAndManagerState::RequestingFriendsList)
		{
			check(OSSScheduler->GetUserInterface().IsValid());
			IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();

			for (int32 UserIdx = 0; UserIdx < UserIds.Num(); UserIdx++)
			{
				TSharedPtr<FOnlineFriend> OnlineFriend = OSSScheduler->GetFriendsInterface()->GetFriend(LocalControllerIndex, *UserIds[UserIdx], EFriendsLists::ToString(EFriendsLists::Default));
				TSharedPtr<FOnlineUser> OnlineUser = OSSScheduler->GetUserInterface()->GetUserInfo(LocalPlayer, *UserIds[UserIdx]);
				if (OnlineFriend.IsValid() && OnlineUser.IsValid())
				{
					TSharedPtr<IFriendItem> Existing;
					for (auto FriendEntry : PendingFriendsList)
					{
						if (*FriendEntry->GetUniqueID() == *UserIds[UserIdx])
						{
							Existing = FriendEntry;
							break;
						}
					}
					if (Existing.IsValid())
					{
						Existing->SetOnlineUser(OnlineUser);
						Existing->SetOnlineFriend(OnlineFriend);
					}
					else
					{
						TSharedPtr<FFriendFriendItem> FriendItem = MakeShareable(new FFriendFriendItem(OnlineFriend, OnlineUser, EFriendsDisplayLists::DefaultDisplay, SharedThis(this)));
						PendingFriendsList.Add(FriendItem);
						FriendItem->SetChachedOnline(FriendItem->IsOnline());
					}
				}
				else
				{
					UE_LOG(LogOnline, Verbose, TEXT("PlayerId=%s not found"), *UserIds[UserIdx]->ToDebugString());
				}
			}
			SetState(EFriendsAndManagerState::ProcessFriendsList);
		}
		else if (ManagerState == EFriendsAndManagerState::RequestingRecentPlayersIDs)
		{
			RecentPlayersList.Empty();
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (UserId.IsValid())
			{
				TArray<TSharedRef<FOnlineRecentPlayer>> Players;
				if (OSSScheduler->GetFriendsInterface()->GetRecentPlayers(*UserId, FString(), Players))
				{
					for (const auto& RecentPlayer : Players)
					{
						TSharedRef<FFriendRecentPlayerItem> RecentPlayerItem = MakeShareable(new FFriendRecentPlayerItem(RecentPlayer));
						TSharedPtr<FOnlineUser> OnlineUser = OSSScheduler->GetUserInterface()->GetUserInfo(LocalPlayer, *RecentPlayer->GetUserId());
						if (OnlineUser.IsValid())
						{
							RecentPlayerItem->SetOnlineUser(OnlineUser);

							bool PlayerBlocked = false;
							for (const auto& BlockedPlayer : BlockedPlayersList)
							{
								if (BlockedPlayer->GetName() == RecentPlayerItem->GetName())
								{
									PlayerBlocked = true;
									break;
								}
							}
							if (!PlayerBlocked)
							{
								RecentPlayersList.Add(RecentPlayerItem);
							}
						}
						else
						{
							FString InvalidUserId = RecentPlayerItem->GetUniqueID()->ToString();
							UE_LOG(LogOnline, VeryVerbose, TEXT("Hiding recent player that we could not obtain info for (eg. disabled player), id: %s"), *InvalidUserId);
						}
					}
				}
			}
			OnFriendsListUpdated().Broadcast();
			SetState(EFriendsAndManagerState::Idle);
		}
		else if (ManagerState == EFriendsAndManagerState::RequestingBlockedPlayersIDs)
		{
			BlockedPlayersList.Empty();
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (UserId.IsValid())
			{
				TArray<TSharedRef<FOnlineBlockedPlayer>> Players;
				if (OSSScheduler->GetFriendsInterface()->GetBlockedPlayers(*UserId, Players))
				{
					for (const auto& BlockedPlayer : Players)
					{
						TSharedRef<FFriendBlockedPlayerItem> BlockedPlayerItem = MakeShareable(new FFriendBlockedPlayerItem(BlockedPlayer));
						TSharedPtr<FOnlineUser> OnlineUser = OSSScheduler->GetUserInterface()->GetUserInfo(LocalPlayer, *BlockedPlayer->GetUserId());
						if (OnlineUser.IsValid())
						{
							BlockedPlayerItem->SetOnlineUser(OnlineUser);
							BlockedPlayersList.Add(BlockedPlayerItem);
						}
						else
						{
							FString InvalidUserId = BlockedPlayerItem->GetUniqueID()->ToString();
							UE_LOG(LogOnline, VeryVerbose, TEXT("Hiding blocked player that we could not obtain info for (eg. disabled player), id: %s"), *InvalidUserId);
						}
					}
				}
			}
			OnFriendsListUpdated().Broadcast();
			SetState(EFriendsAndManagerState::Idle);
		}
		else if (ManagerState == EFriendsAndManagerState::RequestingImportableFriendNames)
		{
			check(OSSScheduler->GetUserInterface().IsValid());
			IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();

			for (auto UserId : UserIds)
			{
				TSharedPtr<FOnlineUser> OnlineUser = OSSScheduler->GetUserInterface()->GetUserInfo(LocalPlayer, *UserId);
				if (OnlineUser.IsValid())
				{
					auto FriendCheckFn = [UserId](const TSharedPtr<IFriendItem>& FriendItem)
					{
						return *FriendItem->GetUniqueID() == *UserId;
					};
					if (!ExternalPlayersList.FindByPredicate(FriendCheckFn) &&
						!FriendsList.FindByPredicate(FriendCheckFn))
					{
						ExternalPlayersList.Add(MakeShareable(new FFriendImportPlayerItem(OnlineUser.ToSharedRef(), CurrentQueryImportableUserIdsAuthType)));
					}
				}
			}
			CurrentQueryImportableUserIdsAuthType.Empty();
			OnFriendsListUpdated().Broadcast();

			if (QueryImportableUserIds.Num() > 0)
			{
				RequestImportableFriendQuery();
			}
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	bool ProcessFriendsList()
	{
		struct FCompareGroupByName
		{
			FORCEINLINE bool operator()(const TSharedPtr<IFriendItem> A, const TSharedPtr<IFriendItem> B) const
			{
				check(A.IsValid());
				check(B.IsValid());
				return (A->GetName() > B->GetName());
			}
		};

		bool bChanged = false;
		if (PendingFriendsList.Num() != FriendsList.Num())
		{
			bChanged = true;
		}
		else
		{
			FriendsList.Sort(FCompareGroupByName());
			PendingFriendsList.Sort(FCompareGroupByName());
			for (int32 Index = 0; Index < FriendsList.Num(); Index++)
			{
				if (PendingFriendsList[Index]->IsUpdated() || FriendsList[Index]->GetUniqueID() != PendingFriendsList[Index]->GetUniqueID())
				{
					bChanged = true;
					break;
				}
			}
		}

		if (bChanged)
		{
			for (int32 Index = 0; Index < PendingFriendsList.Num(); Index++)
			{
				PendingFriendsList[Index]->ClearUpdated();
				EInviteStatus::Type FriendStatus = PendingFriendsList[Index].Get()->GetOnlineFriend()->GetInviteStatus();
				if (FriendStatus == EInviteStatus::PendingInbound)
				{
					if (NotifiedRequest.Contains(PendingFriendsList[Index].Get()->GetUniqueID()) == false)
					{
						SendFriendNotification(PendingFriendsList[Index].ToSharedRef());
					}
				}
			}
			FriendByNameInvites.Empty();
			FriendsList = PendingFriendsList;
		}
		PendingFriendsList.Empty();
		return bChanged;
	}

	void RefreshList()
	{
		FilteredFriendsList.Empty();

		for (const auto& Friend : FriendsList)
		{
			if (!Friend->IsPendingDelete())
			{
				FilteredFriendsList.Add(Friend);
			}
		}

		OnFriendsListUpdated().Broadcast();
	}

	void SendFriendRequests()
	{
		IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
		if (UserInterface.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (UserId.IsValid())
			{
				for (int32 Index = 0; Index < FriendByNameRequests.Num(); Index++)
				{
					UserInterface->QueryUserIdMapping(*UserId, FriendByNameRequests[Index].LookupName, OnQueryUserIdMappingCompleteDelegate);
				}
			}
		}
	}

	void SendImportableFriendNameRequests()
	{
		IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
		if (UserInterface.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (UserId.IsValid())
			{
				bool Successful = false;
				if (QueryImportableUserIds.Num() > 0)
				{
					auto FirstIt = QueryImportableUserIds.CreateIterator();
					if (FirstIt)
					{
						FString AuthType = FirstIt.Key();
						TArray<TSharedRef<const FUniqueNetId>> Ids;
						QueryImportableUserIds.RemoveAndCopyValue(AuthType, Ids);

						if (UserInterface->QueryUserInfo(LocalControllerIndex, Ids))
						{
							CurrentQueryImportableUserIdsAuthType = AuthType;
							Successful = true;
						}
					}
				}
				if (!Successful)
				{
					if (QueryImportableUserIds.Num() > 0)
					{
						RequestImportableFriendQuery();
					}
					SetState(EFriendsAndManagerState::Idle);
				}
			}
		}
	}

	void OnQueryUserIdMappingComplete(bool bWasSuccessful, const FUniqueNetId& RequestingUserId, const FString& DisplayName, const FUniqueNetId& IdentifiedUserId, const FString& Error)
	{
		check(OSSScheduler->GetUserInterface().IsValid());

		EFindFriendResult::Type FindFriendResult = EFindFriendResult::NotFound;

		FFriendNameRequest Request(DisplayName);
		int RequestFoundIx = FriendByNameRequests.Find(Request);
		if (RequestFoundIx != INDEX_NONE)
		{
			Request = FriendByNameRequests[RequestFoundIx];
		}

		if (bWasSuccessful && IdentifiedUserId.IsValid())
		{
			TSharedPtr<IFriendItem> ExistingFriend = FindUser(IdentifiedUserId);
			if (ExistingFriend.IsValid())
			{
				if (ExistingFriend->GetInviteStatus() == EInviteStatus::Accepted)
				{
					OnAddToast().Broadcast(LOCTEXT("FriendToastAlreadyFriends", "Already friends"));
					FindFriendResult = EFindFriendResult::AlreadyFriends;
				}
				else
				{
					OnAddToast().Broadcast(LOCTEXT("FriendToastAlreadyRequested", "Friend already requested"));

					FindFriendResult = EFindFriendResult::FriendsPending;
				}
			}
			else if (IdentifiedUserId == RequestingUserId)
			{
				OnAddToast().Broadcast(LOCTEXT("FriendToastCantFriendSelf", "Can't friend yourself"));
				FindFriendResult = EFindFriendResult::AddingSelfFail;
			}
			else
			{
				TSharedPtr<const FUniqueNetId> FriendId = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(IdentifiedUserId.ToString());
				PendingOutgoingFriendRequests.Add(FriendId.ToSharedRef());
				FriendByNameInvites.AddUnique(DisplayName);

				FindFriendResult = EFindFriendResult::Success;
			}
		}
		else
		{
			FText DiplayMessage;
			if (Request.bFoundExternal)
			{
				DiplayMessage = FText::Format(LOCTEXT("FriendFoundButNotMapped", "{0} has no Epic account"), FText::FromString(DisplayName));
			}
			else
			{
				DiplayMessage = FText::Format(LOCTEXT("FriendNotFound", "{0} not found"), FText::FromString(DisplayName));
			}
			OnAddToast().Broadcast(DiplayMessage);
		}

		bool bRecentPlayer = false;
		if (FindFriendResult == EFindFriendResult::Success)
		{
			bRecentPlayer = FindRecentPlayer(IdentifiedUserId).IsValid();
		}

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_AddFriend(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex),
			                                                  DisplayName,
			                                                  IdentifiedUserId,
			                                                  FindFriendResult,
			                                                  bRecentPlayer);
		}

		if (RequestFoundIx != INDEX_NONE)
		{
			FriendByNameRequests.RemoveAt(RequestFoundIx);
		}
		if (FriendByNameRequests.Num() == 0)
		{
			if (PendingOutgoingFriendRequests.Num() > 0)
			{
				for (int32 Index = 0; Index < PendingOutgoingFriendRequests.Num(); Index++)
				{
					FOnSendInviteComplete Delegate = FOnSendInviteComplete::CreateSP(this, &FFriendsServiceImpl::OnSendInviteComplete);
					OSSScheduler->GetFriendsInterface()->SendInvite(LocalControllerIndex, PendingOutgoingFriendRequests[Index].Get(), EFriendsLists::ToString(EFriendsLists::Default), Delegate);
					OnAddToast().Broadcast(LOCTEXT("FriendRequestSent", "Request Sent"));

					NotificationService->SendFriendInviteSentNotification(DisplayName);
				}
			}
			else
			{
				SetState(EFriendsAndManagerState::Idle);
			}
		}
	}

	void OnSendInviteComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& FriendId, const FString& ListName, const FString& ErrorStr)
	{
		PendingOutgoingFriendRequests.RemoveAt(0);

		if (PendingOutgoingFriendRequests.Num() == 0)
		{
			RequestListRefresh();
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	void OnSendInviteByOnlineUserComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& FriendId, const FString& ListName, const FString& ErrorStr)
	{
		RequestListRefresh();
	}

	void OnFriendsListChanged()
	{
		if (ManagerState == EFriendsAndManagerState::Idle)
		{
			RequestListRefresh();
		}
	}

	void OnPresenceReceived(const FUniqueNetId& UserId, const TSharedRef<FOnlineUserPresence>& NewPresence)
	{
		TSharedPtr<const FUniqueNetId> SelfId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
		bool bIsSelf = (SelfId.IsValid() && UserId == *SelfId);
		bool bFriendNotificationsBound = NotificationService->OnSendNotification().IsBound();
		int32 OnlineFriendCount = 0;
		for (auto Friend : FriendsList)
		{
			if (Friend->IsOnline())
			{
				OnlineFriendCount++;
			}
		}

		const FVariantData* AppId = NewPresence->Status.Properties.Find(DefaultAppIdKey);

		TSharedPtr<IFriendItem> PresenceFriend = FindUser(UserId);
		if (PresenceFriend.IsValid())
		{
			if (PresenceFriend->IsCachedOnline() != PresenceFriend->IsOnline()
				|| PresenceFriend->GetCachedAppID() != PresenceFriend->GetAppId())
			{
				RefreshList();
			}
			PresenceFriend->SetCachedAppID(PresenceFriend->GetAppId());
			PresenceFriend->SetChachedOnline(PresenceFriend->IsOnline());
		}

		FString Result;
		const FVariantData* OverrideAppId = NewPresence->Status.Properties.Find(OverrideAppIdKey);
		const FVariantData* LegacyId = NewPresence->Status.Properties.Find(TEXT("ClientId"));
		if (OverrideAppId != nullptr && OverrideAppId->GetType() == EOnlineKeyValuePairDataType::String)
		{
			OverrideAppId->GetValue(Result);
		}
		else if (AppId != nullptr && AppId->GetType() == EOnlineKeyValuePairDataType::String)
		{
			AppId->GetValue(Result);
		}
		else if (LegacyId != nullptr && LegacyId->GetType() == EOnlineKeyValuePairDataType::String)
		{
			LegacyId->GetValue(Result);
		}
		WebImageService->RequestTitleIcon(Result);
	}

	void OnFriendInviteReceived(const FUniqueNetId& UserId, const FUniqueNetId& FriendId)
	{
		NotificationService->OnNotificationsAvailable().Broadcast(true);
		RequestListRefresh();
	}

	void OnFriendRemoved(const FUniqueNetId& UserId, const FUniqueNetId& FriendId)
	{
		RequestListRefresh();
	}

	void OnInviteRejected(const FUniqueNetId& UserId, const FUniqueNetId& FriendId)
	{
		RequestListRefresh();
	}

	void OnInviteAccepted(const FUniqueNetId& UserId, const FUniqueNetId& FriendId)
	{
		TSharedPtr<IFriendItem> Friend = FindUser(FriendId);
		if (Friend.IsValid() && !Friend->IsPendingAccepted())
		{
			NotificationService->SendAcceptInviteNotification(Friend);
			Friend->SetPendingAccept();
		}
		RequestListRefresh();
	}

	void OnAcceptInviteComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& FriendId, const FString& ListName, const FString& ErrorStr)
	{
		PendingOutgoingAcceptFriendRequests.Remove(FriendId.ToString());

		TSharedPtr<IFriendItem> Friend = FindUser(FriendId);
		if (bWasSuccessful & Friend.IsValid())
		{
			NotificationService->SendAcceptInviteNotification(Friend);
		}

		if (PendingOutgoingAcceptFriendRequests.Num() > 0)
		{
			SetState(EFriendsAndManagerState::AcceptingFriendRequest);
		}
		else
		{
			RequestListRefresh();
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	void OnDeleteFriendComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& DeletedFriendID, const FString& ListName, const FString& ErrorStr)
	{
		PendingOutgoingDeleteFriendRequests.Remove(DeletedFriendID.ToString());

		if (PendingOutgoingDeleteFriendRequests.Num() > 0)
		{
			SetState(EFriendsAndManagerState::DeletingFriends);
		}
		else
		{
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	void OnBlockedPlayerComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& BlockedPlayerID, const FString& ListName, const FString& ErrorStr)
	{
		PendingOutgoingBlockPlayerRequests.Remove(BlockedPlayerID.ToString());

		if (PendingOutgoingBlockPlayerRequests.Num() > 0)
		{
			SetState(EFriendsAndManagerState::BlockingPlayer);
		}
		else
		{
			SetState(EFriendsAndManagerState::Idle);
			RequestBlockedPlayersListRefresh();
		}
	}

	void OnUnblockedPlayerComplete(int32 LocalPlayer, bool bWasSuccessful, const FUniqueNetId& UnblockedPlayerID, const FString& ListName, const FString& ErrorStr)
	{
		PendingOutgoingUnblockPlayerRequests.Remove(UnblockedPlayerID.ToString());

		if (PendingOutgoingUnblockPlayerRequests.Num() > 0)
		{
			SetState(EFriendsAndManagerState::UnblockingPlayer);
		}
		else
		{
			SetState(EFriendsAndManagerState::Idle);
		}
	}

	void OnBlockListChange(int32 LocalPlayer, const FString& ListName)
	{
		RequestBlockedPlayersListUserInfoRefresh();
	}

	void OnHandleFriendInviteResponse(TSharedPtr<FFriendsAndChatMessage> ChatMessage, EResponseType::Type ResponseType)
	{
		switch (ResponseType)
		{
		case EResponseType::Response_Accept:
			{
				PendingOutgoingAcceptFriendRequests.Add(ChatMessage->GetUniqueID()->ToString());
				TSharedPtr<IFriendItem> User = FindUser(ChatMessage->GetUniqueID().Get());
				if (User.IsValid())
				{
					AcceptFriend(User);
				}
				RequestFriendAcceptRefresh();
			}
			break;
		case EResponseType::Response_Ignore:
		default:
			break;
		}
	}

	void OnGameDestroyed(const FName SessionName, bool bWasSuccessful)
	{
		if (SessionName == GameSessionName)
		{
			RequestRecentPlayersListRefresh();
		}
	}

	void OnPartyMemberExited(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId, const EMemberExitedReason Reason)
	{
		RequestRecentPlayersListRefresh();
	}

	void OnRequestOSSAccepted()
	{
		if (ManagerState == EFriendsAndManagerState::Idle)
		{
			if (bRequiresRequestFriendRefresh)
			{
				bRequiresRequestFriendRefresh = false;
				SetState(EFriendsAndManagerState::RequestingFriendName);
			}
			else if (bRequiresImportableFriendQuery)
			{
				bRequiresImportableFriendQuery = false;
				SetState(EFriendsAndManagerState::RequestingImportableFriendNames);
			}
			else if (bRequiresDeleteFriendRefresh)
			{
				bRequiresDeleteFriendRefresh = false;
				SetState(EFriendsAndManagerState::DeletingFriends);
			}
			else if (bRequiresBlockPlayerRefresh)
			{
				bRequiresBlockPlayerRefresh = false;
				SetState(EFriendsAndManagerState::BlockingPlayer);
			}
			else if (bRequiresUnblockPlayerRefresh)
			{
				bRequiresUnblockPlayerRefresh = false;
				SetState(EFriendsAndManagerState::UnblockingPlayer);
			}
			else if (bRequiresAcceptFriendRefresh)
			{
				bRequiresAcceptFriendRefresh = false;
				SetState(EFriendsAndManagerState::AcceptingFriendRequest);
			}
			else if (bRequiresListRefresh)
			{
				bRequiresListRefresh = false;
				SetState(EFriendsAndManagerState::RequestFriendsListRefresh);
			}
			else if (bRequiresBlockedPlayerListRefresh)
			{
				bRequiresBlockedPlayerListRefresh = false;
				SetState(EFriendsAndManagerState::RequestBlockedPlayersListRefresh);
			}
			else if (bRequestBlockedPlayersListUserInfoRefresh)
			{
				bRequestBlockedPlayersListUserInfoRefresh = false;
				SetState(EFriendsAndManagerState::RequestingBlockedPlayersIDs);
				TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity().IsValid() ? OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex) : nullptr;
				if (UserId.IsValid())
				{
					OnQueryBlockedPlayersComplete(*UserId, true, FString());
				}
			}
			else if (bRequiresRecentPlayersRefresh)
			{
				bRequiresRecentPlayersRefresh = false;

				PendingRecentPlayersQueries = RecentPlayersNamespaces;
				if (PendingRecentPlayersQueries.Num() > 0)
				{
					SetState(EFriendsAndManagerState::RequestRecentPlayersListRefresh);
				}
				else
				{
					SetState(EFriendsAndManagerState::Idle);
				}
			}
			else
			{
				SetState(EFriendsAndManagerState::Idle);
			}
		}
	}

	void SetState(EFriendsAndManagerState::Type NewState)
	{
		ManagerState = NewState;

		switch (NewState)
		{
		case EFriendsAndManagerState::Idle:
			{
				OSSScheduler->ReleaseOSS();
			}
			break;
		case EFriendsAndManagerState::RequestFriendsListRefresh:
			{
				TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity().IsValid() ? OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex) : nullptr;
				if (UserId.IsValid())
				{
					FOnReadFriendsListComplete Delegate = FOnReadFriendsListComplete::CreateSP(this, &FFriendsServiceImpl::OnReadFriendsListComplete);
					if (OSSScheduler->GetFriendsInterface()->ReadFriendsList(LocalControllerIndex, EFriendsLists::ToString(EFriendsLists::Default), Delegate))
					{
						SetState(EFriendsAndManagerState::RequestingFriendsList);
					}
					else
					{
						SetState(EFriendsAndManagerState::Idle);
						RequestListRefresh();
					}
				}
				else
				{
					SetState(EFriendsAndManagerState::Idle);
				}
			}
			break;
		case EFriendsAndManagerState::RequestRecentPlayersListRefresh:
			{
				FString RecentPlayersNamespace = PendingRecentPlayersQueries.Num() > 0 ? PendingRecentPlayersQueries.Pop() : FString();

				bool bRetry = false;
				if (!RecentPlayersNamespace.IsEmpty())
				{
					TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity().IsValid() ? OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex) : nullptr;
					if (UserId.IsValid())
					{
						if (OSSScheduler->GetFriendsInterface()->QueryRecentPlayers(*UserId, RecentPlayersNamespace))
						{
							SetState(EFriendsAndManagerState::RequestingRecentPlayersIDs);
						}
						else
						{
							bRetry = true;
						}
					}
				}

				if (bRetry)
				{
					SetState(EFriendsAndManagerState::Idle);
					RequestRecentPlayersListRefresh();
				}
			}
			break;
		case EFriendsAndManagerState::RequestBlockedPlayersListRefresh:
			{
				bool bRetry = false;

				TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity().IsValid() ? OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex) : nullptr;
				if (UserId.IsValid())
				{
					if (OSSScheduler->GetFriendsInterface()->QueryBlockedPlayers(*UserId))
					{
						SetState(EFriendsAndManagerState::RequestingBlockedPlayersIDs);
					}
					else
					{
						bRetry = true;
					}
				}

				if (bRetry)
				{
					SetState(EFriendsAndManagerState::Idle);
					RequestBlockedPlayersListRefresh();
				}
			}
			break;
		case EFriendsAndManagerState::ProcessFriendsList:
			{
				if (ProcessFriendsList())
				{
					RefreshList();
				}
				SetState(EFriendsAndManagerState::Idle);
			}
			break;
		case EFriendsAndManagerState::RequestingFriendName:
			{
				SendFriendRequests();
			}
			break;
		case EFriendsAndManagerState::RequestingImportableFriendNames:
			{
				SendImportableFriendNameRequests();
			}
			break;
		case EFriendsAndManagerState::DeletingFriends:
			{
				if (OSSScheduler->GetFriendsInterface().IsValid())
				{
					if (PendingOutgoingDeleteFriendRequests.Num() > 0)
					{
						TSharedPtr<const FUniqueNetId> PlayerId = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(PendingOutgoingDeleteFriendRequests[0]);
						OSSScheduler->GetFriendsInterface()->DeleteFriend(LocalControllerIndex, *PlayerId, EFriendsLists::ToString(EFriendsLists::Default));
					}
					else
					{
						SetState(EFriendsAndManagerState::Idle);
					}
				}
			}
			break;
		case EFriendsAndManagerState::BlockingPlayer:
			{
				if (OSSScheduler->GetFriendsInterface().IsValid())
				{
					if (PendingOutgoingBlockPlayerRequests.Num() > 0)
					{
						TSharedPtr<const FUniqueNetId> PlayerId = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(PendingOutgoingBlockPlayerRequests[0]);
						OSSScheduler->GetFriendsInterface()->BlockPlayer(LocalControllerIndex, *PlayerId);
					}
					else
					{
						SetState(EFriendsAndManagerState::Idle);
					}
				}
			}
			break;
		case EFriendsAndManagerState::UnblockingPlayer:
			{
				if (OSSScheduler->GetFriendsInterface().IsValid())
				{
					if (PendingOutgoingUnblockPlayerRequests.Num() > 0)
					{
						TSharedPtr<const FUniqueNetId> PlayerId = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(PendingOutgoingUnblockPlayerRequests[0]);
						OSSScheduler->GetFriendsInterface()->UnblockPlayer(LocalControllerIndex, *PlayerId);
					}
					else
					{
						SetState(EFriendsAndManagerState::Idle);
					}
				}
			}
			break;
		case EFriendsAndManagerState::AcceptingFriendRequest:
			{
				if (OSSScheduler->GetFriendsInterface().IsValid())
				{
					if (PendingOutgoingAcceptFriendRequests.Num() > 0)
					{
						TSharedPtr<const FUniqueNetId> PlayerId = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(PendingOutgoingAcceptFriendRequests[0]);
						FOnAcceptInviteComplete Delegate = FOnAcceptInviteComplete::CreateSP(this, &FFriendsServiceImpl::OnAcceptInviteComplete);
						OSSScheduler->GetFriendsInterface()->AcceptInvite(LocalControllerIndex, *PlayerId, EFriendsLists::ToString(EFriendsLists::Default), Delegate);
					}
					else
					{
						SetState(EFriendsAndManagerState::Idle);
					}
				}
			}
			break;
		default:
			break;
		}
	}

	void SendFriendNotification(TSharedRef<IFriendItem> FriendItem)
	{
		if (FriendItem->GetInviteStatus() == EInviteStatus::PendingInbound)
		{
			if (NotifiedRequest.Contains(FriendItem->GetUniqueID()) == false)
			{
				NotificationService->SendFriendInviteNotification(FriendItem, OnFriendInviteResponseDelegate);
				NotifiedRequest.Add(FriendItem->GetUniqueID());
			}
		}
	}

	DECLARE_DERIVED_EVENT(FFriendsService, IFriendsService::FOnFriendsUpdated, FOnFriendsUpdated)

	virtual FOnFriendsUpdated& OnFriendsListUpdated()
	{
		return OnFriendsListUpdatedDelegate;
	}

	DECLARE_DERIVED_EVENT(FFriendsService, FFriendsService::FOnAddToast, FOnAddToast)

	virtual FOnAddToast& OnAddToast()
	{
		return OnAddToastDelegate;
	}

private:
	FFriendsServiceImpl(const TSharedRef<FOSSScheduler>& InOSSScheduler, const TSharedRef<class FChatNotificationService>& InNotificationService, const TSharedRef<class FWebImageService>& InWebImageService)
		: ManagerState(EFriendsAndManagerState::OffLine)
		, bRequiresListRefresh(false)
		, bRequiresRecentPlayersRefresh(false)
		, bRequiresAcceptFriendRefresh(false)
		, bRequiresDeleteFriendRefresh(false)
		, bRequiresBlockPlayerRefresh(false)
		, bRequiresUnblockPlayerRefresh(false)
		, bRequiresBlockedPlayerListRefresh(false)
		, bRequestBlockedPlayersListUserInfoRefresh(false)
		, bRequiresRequestFriendRefresh(false)
		, bRequiresImportableFriendQuery(false)
		, LocalControllerIndex(0)
	{
		OSSScheduler = InOSSScheduler;
		NotificationService = InNotificationService;
		WebImageService = InWebImageService;

		FriendByNameRequests.Empty();
	}

	EFriendsAndManagerState::Type ManagerState;
	bool bRequiresListRefresh;
	bool bRequiresRecentPlayersRefresh;
	bool bRequiresAcceptFriendRefresh;
	bool bRequiresDeleteFriendRefresh;
	bool bRequiresBlockPlayerRefresh;
	bool bRequiresUnblockPlayerRefresh;
	bool bRequiresBlockedPlayerListRefresh;
	bool bRequestBlockedPlayersListUserInfoRefresh;
	bool bRequiresRequestFriendRefresh;
	bool bRequiresImportableFriendQuery;
	int32 LocalControllerIndex;
	TArray<FString> FriendByNameInvites;

	struct FFriendNameRequest
	{
		FFriendNameRequest(const FString& InLookupName = FString(), bool InbFoundExternal = false)
			: LookupName(InLookupName)
			, bFoundExternal(InbFoundExternal) {}

		bool operator==(const FFriendNameRequest& Other) const { return Other.LookupName == LookupName; }

		FString LookupName;
		bool bFoundExternal;
	};

	TArray<FFriendNameRequest> FriendByNameRequests;
	TArray<TSharedRef<const FUniqueNetId>> PendingOutgoingFriendRequests;
	TArray<TSharedPtr<IFriendItem>> PendingFriendsList;
	TArray<TSharedPtr<IFriendItem>> FilteredFriendsList;
	TArray<TSharedPtr<IFriendItem>> FilteredOutgoingList;
	TArray<TSharedPtr<IFriendItem>> FriendsList;
	TArray<TSharedPtr<IFriendItem>> RecentPlayersList;
	TArray<TSharedPtr<IFriendItem>> BlockedPlayersList;
	TArray<FString> MuteList;
	TArray<TSharedPtr<IFriendItem>> ExternalPlayersList;
	TArray<FString> RecentPlayersNamespaces;
	TArray<FString> PendingRecentPlayersQueries;

	TMap<FString, TArray<TSharedRef<const FUniqueNetId>>> QueryImportableUserIds;
	FString CurrentQueryImportableUserIdsAuthType;
	TMap<FString, FOnlineUserPresence> OldUserPresenceMap;

	TArray<TSharedPtr<const FUniqueNetId>> NotifiedRequest;
	TArray<FString> PendingOutgoingDeleteFriendRequests;
	TArray<FString> PendingOutgoingAcceptFriendRequests;
	TArray<FString> PendingOutgoingBlockPlayerRequests;
	TArray<FString> PendingOutgoingUnblockPlayerRequests;

	FOnAddToast OnAddToastDelegate;
	FOnFriendsUpdated OnFriendsListUpdatedDelegate;
	FOnQueryRecentPlayersCompleteDelegate OnQueryRecentPlayersCompleteDelegate;
	FOnQueryBlockedPlayersCompleteDelegate OnQueryBlockedPlayersCompleteDelegate;
	FOnDeleteFriendCompleteDelegate OnDeleteFriendCompleteDelegate;
	FOnBlockedPlayerCompleteDelegate OnBlockedPlayerCompleteDelegate;
	FOnUnblockedPlayerCompleteDelegate OnUnblockedPlayerCompleteDelegate;
	FOnBlockListChangeDelegate OnOnBlockListChangeDelegate;
	IOnlineUser::FOnQueryUserMappingComplete OnQueryUserIdMappingCompleteDelegate;
	FOnQueryUserInfoCompleteDelegate OnQueryUserInfoCompleteDelegate;
	FOnFriendsChangeDelegate OnFriendsListChangedDelegate;
	FOnInviteReceivedDelegate OnFriendInviteReceivedDelegate;
	FOnFriendRemovedDelegate OnFriendRemovedDelegate;
	FOnInviteRejectedDelegate OnFriendInviteRejectedDelegate;
	FOnInviteAcceptedDelegate OnFriendInviteAcceptedDelegate;
	IChatNotificationService::FOnNotificationResponseDelegate OnFriendInviteResponseDelegate;
	FOnPresenceReceivedDelegate OnPresenceReceivedCompleteDelegate;
	FOnDestroySessionCompleteDelegate OnDestroySessionCompleteDelegate;
	FOnPartyMemberExitedDelegate OnPartyMemberExitedDelegate;
	IOnlineUser::FOnQueryExternalIdMappingsComplete OnQueryExternalIdMappingsCompleteDelegate;

	FOSSScheduler::FOnRequestOSSAccepted OnRequestOSSAcceptedDelegate;

	FDelegateHandle OnQueryRecentPlayersCompleteDelegateHandle;
	FDelegateHandle OnBlockedPlayerListCompleteDelegateHandle;
	FDelegateHandle OnFriendsListChangedDelegateHandle;
	FDelegateHandle OnFriendInviteReceivedDelegateHandle;
	FDelegateHandle OnFriendRemovedDelegateHandle;
	FDelegateHandle OnPlayerBlockedCompleteDelegateHandle;
	FDelegateHandle OnPlayerUnblockedCompleteDelegateHandle;
	FDelegateHandle OnOnBlockListChangeDelegateHandle;
	FDelegateHandle OnFriendInviteRejectedDelegateHandle;
	FDelegateHandle OnFriendInviteAcceptedDelegateHandle;
	FDelegateHandle OnReadFriendsCompleteDelegateHandle;
	FDelegateHandle OnDeleteFriendCompleteDelegateHandle;
	FDelegateHandle OnQueryUserInfoCompleteDelegateHandle;
	FDelegateHandle OnPresenceReceivedCompleteDelegateHandle;
	FDelegateHandle OnDestroySessionCompleteDelegateHandle;
	FDelegateHandle OnPartyMemberExitedDelegateHandle;

	TSharedPtr<class FChatNotificationService> NotificationService;

	TSharedPtr<FOSSScheduler> OSSScheduler;

	TSharedPtr<FWebImageService> WebImageService;

	friend FFriendsServiceFactory;
};

TSharedRef<FFriendsService> FFriendsServiceFactory::Create(const TSharedRef<FOSSScheduler>& OSSScheduler, const TSharedRef<class FChatNotificationService>& NotificationService, const TSharedRef<class FWebImageService>& WebImageService)
{
	TSharedRef<FFriendsServiceImpl> FriendsService(new FFriendsServiceImpl(OSSScheduler, NotificationService, WebImageService));
	return FriendsService;
}

#undef LOCTEXT_NAMESPACE
