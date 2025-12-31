// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "GameAndPartyService.h"

#include "OSSScheduler.h"
#include "ChatNotificationService.h"

#include "FriendPartyInviteItem.h"
#include "FriendGameInviteItem.h"
#include "FriendsService.h"

#include "FriendsAndChatAnalytics.h"

#define LOCTEXT_NAMESPACE ""

class FReceivedGameInvite
{
public:
	FReceivedGameInvite(
		const TSharedRef<const FUniqueNetId>& InFromId,
		const FOnlineSessionSearchResult& InInviteResult,
		const FString& InAppId)
		: FromId(InFromId)
		, InviteResult(new FOnlineSessionSearchResult(InInviteResult))
		, AppId(InAppId) {}

	TSharedRef<const FUniqueNetId> FromId;
	TSharedRef<FOnlineSessionSearchResult> InviteResult;
	FString AppId;
	bool operator==(const FReceivedGameInvite& Other) const
	{
		return *Other.FromId == *FromId && Other.AppId == AppId;
	}
};

class FReceivedPartyInvite
{
public:
	FReceivedPartyInvite(
		const TSharedRef<const FUniqueNetId>& InFromId,
		const TSharedRef<IOnlinePartyJoinInfo>& InPartyJoinInfo)
		: FromId(InFromId)
		, PartyJoinInfo(InPartyJoinInfo) {}

	TSharedRef<const FUniqueNetId> FromId;
	TSharedRef<IOnlinePartyJoinInfo> PartyJoinInfo;
	bool operator==(const FReceivedPartyInvite& Other) const
	{
		return *Other.FromId == *FromId || *Other.PartyJoinInfo->GetPartyId() == *PartyJoinInfo->GetPartyId();
	}
};

class FGameAndPartyServiceImpl :
	public FGameAndPartyService
{
public:
	virtual void Login() override
	{
		Logout();
		OnPresenceReceivedCompleteDelegate = FOnPresenceReceivedDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnPresenceReceived);
		OnQueryUserInfoCompleteDelegate = FOnQueryUserInfoCompleteDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnQueryUserInfoComplete);
		OnGameInviteReceivedDelegate = FOnSessionInviteReceivedDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnGameInviteReceived);
		OnPartyInviteReceivedDelegate = FOnPartyInviteReceivedDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnPartyInviteReceived);
		OnPartyMemberJoinedDelegate = FOnPartyMemberJoinedDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnPartyMemberJoined);
		OnPartyMemberExitedDelegate = FOnPartyMemberExitedDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnPartyMemberExited);

		OnGameInviteResponseDelegate = IChatNotificationService::FOnNotificationResponseDelegate::CreateSP(this, &FGameAndPartyServiceImpl::OnHandleGameInviteResponse);
		OnPresenceReceivedCompleteDelegateHandle = OSSScheduler->GetPresenceInterface()->AddOnPresenceReceivedDelegate_Handle(OnPresenceReceivedCompleteDelegate);
		OnQueryUserInfoCompleteDelegateHandle = OSSScheduler->GetUserInterface()->AddOnQueryUserInfoCompleteDelegate_Handle(LocalControllerIndex, OnQueryUserInfoCompleteDelegate);
		OnGameInviteReceivedDelegateHandle = OSSScheduler->GetSessionInterface()->AddOnSessionInviteReceivedDelegate_Handle(OnGameInviteReceivedDelegate);
		OnPartyInviteReceivedDelegateHandle = OSSScheduler->GetPartyInterface()->AddOnPartyInviteReceivedDelegate_Handle(OnPartyInviteReceivedDelegate);
		OnPartyMemberJoinedDelegateHandle = OSSScheduler->GetPartyInterface()->AddOnPartyMemberJoinedDelegate_Handle(OnPartyMemberJoinedDelegate);
		OnPartyMemberExitedDelegateHandle = OSSScheduler->GetPartyInterface()->AddOnPartyMemberExitedDelegate_Handle(OnPartyMemberExitedDelegate);

		OnRequestOSSAcceptedDelegate = FOSSScheduler::FOnRequestOSSAccepted::CreateSP(this, &FGameAndPartyServiceImpl::OnRequestOSSAccepted);

		ProcessExistingPartyInvites();

		if (UpdatePartyTickerDelegate.IsBound() == false)
		{
			UpdatePartyTickerDelegate = FTickerDelegate::CreateSP(this, &FGameAndPartyServiceImpl::Tick);
		}

		UpdatePartyTickerDelegateHandle = FTicker::GetCoreTicker().AddTicker(UpdatePartyTickerDelegate);
	}

	virtual void Logout() override
	{
		PendingGameInvitesList.Empty();
		if (OSSScheduler.IsValid())
		{
			if (OSSScheduler->GetUserInterface().IsValid())
			{
				OSSScheduler->GetUserInterface()->ClearOnQueryUserInfoCompleteDelegate_Handle(LocalControllerIndex, OnQueryUserInfoCompleteDelegateHandle);
			}

			if (OSSScheduler->GetSessionInterface().IsValid())
			{
				OSSScheduler->GetSessionInterface()->ClearOnSessionInviteReceivedDelegate_Handle(OnGameInviteReceivedDelegateHandle);
			}

			if (OSSScheduler->GetPartyInterface().IsValid())
			{
				OSSScheduler->GetPartyInterface()->ClearOnPartyInviteReceivedDelegate_Handle(OnPartyInviteReceivedDelegateHandle);
				OSSScheduler->GetPartyInterface()->ClearOnPartyInviteReceivedDelegate_Handle(OnPartyMemberJoinedDelegateHandle);
				OSSScheduler->GetPartyInterface()->ClearOnPartyInviteReceivedDelegate_Handle(OnPartyMemberExitedDelegateHandle);
			}

			if (OSSScheduler->GetPresenceInterface().IsValid())
			{
				OSSScheduler->GetPresenceInterface()->ClearOnPresenceReceivedDelegate_Handle(OnPresenceReceivedCompleteDelegateHandle);
			}
			if (OSSScheduler->GetUserInterface().IsValid())
			{
				OSSScheduler->GetUserInterface()->ClearOnQueryUserInfoCompleteDelegate_Handle(LocalControllerIndex, OnQueryUserInfoCompleteDelegateHandle);
			}
		}

		if (UpdatePartyTickerDelegate.IsBound())
		{
			FTicker::GetCoreTicker().RemoveTicker(UpdatePartyTickerDelegateHandle);
		}
	}

	DECLARE_DERIVED_EVENT(IGameAndPartyService, IGameAndPartyService::FOnSendGameInvitationRequestedEvent, FOnSendGameInvitationRequestedEvent);

	virtual FOnSendGameInvitationRequestedEvent& OnSendGameInvitationRequested() override
	{
		return SendGameInvitationRequestedEvent;
	}

private:
	FOnSendGameInvitationRequestedEvent SendGameInvitationRequestedEvent;

	void OnPresenceReceived(const FUniqueNetId& UserId, const TSharedRef<FOnlineUserPresence>& NewPresence)
	{
		if (OSSScheduler.IsValid() && OSSScheduler->GetOnlineIdentity().IsValid())
		{
			TSharedPtr<const FUniqueNetId> PlayerUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(0);
			if (PlayerUserId.IsValid())
			{
				TSharedPtr<FOnlineUserPresence> CurrentPresence;
				TArray<FString> InvitesToRemove;
				OSSScheduler->GetPresenceInterface()->GetCachedPresence(*PlayerUserId, CurrentPresence);
				for (auto It = PendingGameInvitesList.CreateConstIterator(); It; ++It)
				{
					if (It.Value()->GetPartyJoinInfo().IsValid())
					{
						if (IsFriendInSameParty(It.Value()))
						{
							InvitesToRemove.Add(It.Key());
						}
					}
					else
					{
						FString CurrentSessionID = CurrentPresence->SessionId.IsValid() ? CurrentPresence->SessionId->ToString() : TEXT("");
						FString InviteSessionID = It.Value()->GetGameSessionId().IsValid() ? It.Value()->GetGameSessionId()->ToString() : TEXT("");
						if ((CurrentSessionID == InviteSessionID) || (GetOnlineStatus() != EOnlinePresenceState::Offline && !It.Value()->IsOnline()))
						{
							if (!CurrentSessionID.IsEmpty())
							{
								InvitesToRemove.Add(It.Key());
							}
						}
					}
				}
				for (auto It = InvitesToRemove.CreateConstIterator(); It; ++It)
				{
					TSharedPtr<IFriendItem>* Existing = PendingGameInvitesList.Find(*It);
					if (Existing != nullptr)
					{
						(*Existing)->SetPendingDelete();
						PendingGameInvitesList.Remove(*It);
					}
					OnGameInvitesUpdated().Broadcast();
				}
			}
		}
	}

	virtual int32 GetFilteredGameInviteList(TArray<TSharedPtr<IFriendItem>>& OutFriendsList) const override
	{
		for (auto It = PendingGameInvitesList.CreateConstIterator(); It; ++It)
		{
			OutFriendsList.Add(It.Value());
		}
		return OutFriendsList.Num();
	}

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const override
	{
		return OSSScheduler->GetGameSessionId();
	}

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId(FString SessionID) const override
	{
		return OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(SessionID);
	}

	virtual bool IsInGameSession() const override
	{
		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetSessionInterface().IsValid() &&
			OSSScheduler->GetSessionInterface()->GetNamedSession(GameSessionName) != nullptr)
		{
			return true;
		}
		return false;
	}

	virtual bool ShouldUseGameChatForPartyOutput() override
	{
		if (IsInGameChat() && ShouldCombineGameChatIntoPartyTab())
		{
			return true;
		}
		return false;
	}

	virtual void SetShouldCombineGameChatIntoPartyTab(bool bShouldCombine) override
	{
		bIsCombiningGameAndPartyChat = bShouldCombine;
	}

	virtual bool ShouldCombineGameChatIntoPartyTab() const override
	{
		return bIsCombiningGameAndPartyChat;
	}

	virtual bool IsInPartyChat() const override
	{
		return bPartyChatIsEnabled;
	}

	virtual void AddCharacterNameDelgate(FOnGetCharacterName InGetNameDelegate) override
	{
		GetNameDelegate = InGetNameDelegate;
	}

	virtual const TArray<TSharedPtr<IFriendItem>>& GetPartyMembers() override
	{
		RefreshPartyMembers(true);
		return PartyMembers;
	}

	virtual void SetTeamChatEnabled(bool bEnable) override
	{
		bIsTeamChatEnabled = bEnable;
	}

	virtual bool IsTeamChatEnabled() const override
	{
		return bIsTeamChatEnabled;
	}

	virtual bool IsInTeamChat() const override
	{
		return bIsInTeamChat;
	}

	virtual const TArray<TSharedPtr<IFriendItem>>& GetTeamMembers() override
	{
		RefreshTeamMembers(false);
		return TeamMembers;
	}

	virtual bool IsLiveStreaming() const override
	{
		return bIsLiveStreaming;
	}

	virtual bool IsInGameChat() const override
	{
		return bGameChatIsEnabled;
	}

	virtual void EnablePartyChat(const FChatRoomId& ChatRoomID)
	{
		PartyChatRoomID = ChatRoomID;
		RefreshPartyMembers(true);
		OnPartyMembersChanged().Broadcast();
		bool bPartyChatWasOff = bPartyChatIsEnabled == false;
		bPartyChatIsEnabled = true;
		if (bPartyChatWasOff)
		{
			OnPartyChatChanged().Broadcast();
		}
	}

	void RefreshPartyMembers(bool bForceUpdate)
	{
		if (bForceUpdate || (!PartyChatRoomID.IsEmpty() && PartyMembers.Num() == 0))
		{
			PartyMembers.Empty();
			OSSScheduler->EnumerateTeamMembers(PartyChatRoomID, PartyMembers);

			if (OSSScheduler->GetOnlineIdentity().IsValid())
			{
				TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (LocalUserId.IsValid())
				{
					for (const auto PartyMember : PartyMembers)
					{
						if (*PartyMember->GetUniqueID() == *LocalUserId)
						{
							PartyMembers.Remove(PartyMember);
							break;
						}
					}
				}
			}
		}
	}

	virtual void DisablePartyChat()
	{
		PartyChatRoomID.Empty();
		PartyMembers.Empty();
		OnPartyMembersChanged().Broadcast();
		bool bPartyChatWasOn = bPartyChatIsEnabled == true;
		bPartyChatIsEnabled = false;
		if (bPartyChatWasOn)
		{
			OnPartyChatChanged().Broadcast();
		}
	}

	virtual void EnableGameChat()
	{
		bool bGameChatWasOff = bGameChatIsEnabled == false;
		bGameChatIsEnabled = true;
		if (bGameChatWasOff)
		{
			OnGameChatChanged().Broadcast();
		}
	}

	virtual void DisableGameChat()
	{
		bool bGameChatWasOn = bGameChatIsEnabled == true;
		bGameChatIsEnabled = false;
		if (bGameChatWasOn)
		{
			OnGameChatChanged().Broadcast();
		}
	}

	virtual void EnableLiveStreaming() override
	{
		bIsLiveStreaming = true;
	}

	virtual void DisableLiveStreaming() override
	{
		bIsLiveStreaming = false;
	}

	virtual void EnableTeamChat(const FChatRoomId& ChatRoomID) override
	{
		TeamChatRoomID = ChatRoomID;

		RefreshTeamMembers(true);
		OnTeamMembersChanged().Broadcast();

		if (!bIsInTeamChat)
		{
			bIsInTeamChat = true;
			OnTeamChatChanged().Broadcast(true);
		}
	}

	void RefreshTeamMembers(bool bForceUpdate)
	{
		if (bForceUpdate || (!TeamChatRoomID.IsEmpty() && TeamMembers.Num() == 0))
		{
			TeamMembers.Empty();
			OSSScheduler->EnumerateTeamMembers(TeamChatRoomID, TeamMembers);

			IOnlineIdentityPtr OnlineIdentiry = OSSScheduler->GetOnlineIdentity();
			if (OnlineIdentiry.IsValid())
			{
				TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (LocalUserId.IsValid())
				{
					for (const auto PartyMember : TeamMembers)
					{
						if (*PartyMember->GetUniqueID() == *LocalUserId)
						{
							TeamMembers.Remove(PartyMember);
							break;
						}
					}
				}
			}
		}
	}

	virtual void DisableTeamChat() override
	{
		bIsInTeamChat = false;
		TeamMembers.Empty();
		FriendsService->UnMuteAll();
		OnTeamMembersChanged().Broadcast();
		OnTeamChatChanged().Broadcast(false);
	}

	virtual bool IsLocalPlayerInActiveParty() const override
	{
		if (OSSScheduler.IsValid())
		{
			if (OSSScheduler->GetOnlineIdentity().IsValid())
			{
				TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (LocalUserId.IsValid())
				{
					if (OSSScheduler->GetPartyInterface().IsValid())
					{
						TSharedPtr<const FOnlinePartyId> PartyId = GetActivePartyId();
						if (PartyId.IsValid())
						{
							TSharedPtr<const FOnlineParty> Party = OSSScheduler->GetPartyInterface()->GetParty(*LocalUserId, *PartyId);
							if (Party.IsValid())
							{
								return true;
							}
						}
					}
				}
			}
		}

		return false;
	}

	virtual bool IsLocalPlayerOnPCPlatform() const override
	{
		if (OSSScheduler->GetPlatformAuthType() == "")
		{
			return true;
		}
		return false;
	}

	virtual bool IsFriendInSameSession(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->IsFriendInSameSession(FriendItem);
	}

	virtual bool IsFriendInSameParty(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->IsFriendInSameParty(FriendItem);
	}

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		return OSSScheduler->GetPartyJoinInfo(FriendItem);
	}

	virtual TSharedPtr<const FOnlinePartyId> GetActivePartyId() const override
	{
		TSharedPtr<const FOnlinePartyId> ActivePartyId = nullptr;

		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetPartyInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (LocalUserId.IsValid())
			{
				IOnlinePartyPtr PartyInt = OSSScheduler->GetPartyInterface();
				if (PartyInt.IsValid())
				{
					TSharedPtr<const FOnlineParty> Party = PartyInt->GetParty(*LocalUserId, IOnlinePartySystem::GetPrimaryPartyTypeId());
					if (Party.IsValid())
					{
						ActivePartyId = Party->PartyId;
					}
				}
			}
		}

		return ActivePartyId;
	}

	virtual bool CanInviteToParty() const override
	{
		bool bResult = false;

		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetPartyInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (LocalUserId.IsValid())
			{
				IOnlinePartyPtr PartyInt = OSSScheduler->GetPartyInterface();
				if (PartyInt.IsValid())
				{
					TSharedPtr<const FOnlinePartyId> PartyId = GetActivePartyId();
					TSharedPtr<const FOnlineParty> Party = PartyInt->GetParty(*LocalUserId, *PartyId);
					if (Party.IsValid())
					{
						bResult = Party->CanLocalUserInvite(*LocalUserId);
					}
				}
			}
		}

		return bResult;
	}

	virtual bool IsInJoinableParty() const override
	{
		bool bIsJoinable = false;

		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetPartyInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
			if (LocalUserId.IsValid())
			{
				IOnlinePartyPtr PartyInt = OSSScheduler->GetPartyInterface();
				if (PartyInt.IsValid())
				{
					TSharedPtr<const FOnlinePartyId> PartyId = GetActivePartyId();
					if (PartyId.IsValid())
					{
						TSharedPtr<const FOnlineParty> Party = PartyInt->GetParty(*LocalUserId, *PartyId);
						if (Party.IsValid())
						{
							bIsJoinable = Party->IsJoinable();
						}
					}
				}
			}
		}

		return bIsJoinable;
	}

	virtual bool IsInJoinableGameSession() const override
	{
		bool bIsJoinable = false;

		if (OSSScheduler.IsValid())
		{
			IOnlineSessionPtr SessionInt = OSSScheduler->GetSessionInterface();
			if (SessionInt.IsValid())
			{
				FNamedOnlineSession* Session = SessionInt->GetNamedSession(GameSessionName);
				if (Session)
				{
					bool bPublicJoinable = false;
					bool bFriendJoinable = false;
					bool bInviteOnly = false;
					bool bAllowInvites = false;
					if (Session->GetJoinability(bPublicJoinable, bFriendJoinable, bInviteOnly, bAllowInvites))
					{
						bIsJoinable = bPublicJoinable || bFriendJoinable || bInviteOnly;
					}
				}
			}
		}

		return bIsJoinable;
	}

	virtual bool JoinGameAllowed(const FString& AppId) override
	{
		bool bJoinGameAllowed = false;

		if (bIsInGame)
		{
			bJoinGameAllowed = true;
		}
		else
		{
			TSharedPtr<IFriendsApplicationViewModel>* FriendsApplicationViewModel = ApplicationViewModels.Find(AppId);
			if (FriendsApplicationViewModel != nullptr &&
				(*FriendsApplicationViewModel).IsValid())
			{
				bJoinGameAllowed = (*FriendsApplicationViewModel)->IsAppJoinable();
			}
		}

		return bJoinGameAllowed;
	}

	virtual bool IsInLauncher() const override
	{
		return !bIsInGame;
	}

	virtual void NotifyJoinPartyFail() override
	{
		static const FText JoinFailedMessage = LOCTEXT("JoinPartyFailedMessage", "Join Party Failed");
		NotificationService->SendNotification(JoinFailedMessage.ToString(), EMessageType::JoinGame);
	}

	virtual bool GetCharacterName(const TSharedRef<const FUniqueNetId>& CheckID, FString& OutCharacterName) override
	{
		if (GetNameDelegate.IsBound())
		{
			OutCharacterName = GetNameDelegate.Execute(CheckID);
			return true;
		}
		return false;
	}

	EOnlinePresenceState::Type GetOnlineStatus()
	{
		return OSSScheduler->GetOnlineStatus();
	}

	virtual FString GetSystemAppId() const override
	{
		return OSSScheduler->GetSystemAppId();
	}

	virtual FChatRoomId GetPartyChatRoomId() const override
	{
		return PartyChatRoomID;
	}

	virtual FChatRoomId GetTeamChatRoomId() const override
	{
		return TeamChatRoomID;
	}

	virtual void RejectGameInvite(const TSharedPtr<IFriendItem>& FriendItem) override
	{
		TSharedPtr<IFriendItem>* Existing = PendingGameInvitesList.Find(FriendItem->GetUniqueID()->ToString());
		if (Existing != nullptr)
		{
			(*Existing)->SetPendingDelete();
			PendingGameInvitesList.Remove(FriendItem->GetUniqueID()->ToString());

			TSharedPtr<IOnlinePartyJoinInfo> PartyJoinInfo = FriendItem->GetPartyJoinInfo();
			if (PartyJoinInfo.IsValid())
			{
				TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
				if (UserId.IsValid())
				{
					OSSScheduler->GetPartyInterface()->RejectInvitation(*UserId, *(FriendItem->GetUniqueID()));
				}
			}

			if (OSSScheduler->GetOnlineIdentity().IsValid() &&
				OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
			{
				OSSScheduler->GetAnalytics()->FireEvent_RejectGameInvite(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem->GetUniqueID());
			}
		}
		OnGameInvitesUpdated().Broadcast();
		NotificationService->OnNotificationsAvailable().Broadcast(false);
	}

	virtual void AcceptGameInvite(const TSharedPtr<IFriendItem>& FriendItem) override
	{
		TSharedPtr<IFriendItem>* Existing = PendingGameInvitesList.Find(FriendItem->GetUniqueID()->ToString());
		if (Existing != nullptr)
		{
			(*Existing)->SetPendingDelete();
			PendingGameInvitesList.Remove(FriendItem->GetUniqueID()->ToString());
		}
		OnGameInvitesUpdated().Broadcast();

		FString AdditionalCommandline;

		TSharedPtr<IOnlinePartyJoinInfo> PartyJoinInfo = FriendItem->GetPartyJoinInfo();
		if (PartyJoinInfo.IsValid() && PartyJoinInfo->IsValid())
		{
			OnFriendsJoinParty().Broadcast(*FriendItem->GetUniqueID(), PartyJoinInfo.ToSharedRef(), true);

			AdditionalCommandline = OSSScheduler->GetPartyInterface()->MakeTokenFromJoinInfo(*PartyJoinInfo);
		}
		else if (FriendItem.IsValid() && FriendItem->GetGameSessionId().IsValid())
		{
			AdditionalCommandline =
				TEXT("-invitesession=") + FriendItem->GetGameSessionId()->ToString() +
				TEXT(" -invitefrom=") + FriendItem->GetUniqueID()->ToString();

			NotificationService->OnJoinGame().Broadcast(*FriendItem->GetUniqueID(), *FriendItem->GetGameSessionId());
		}

		TSharedPtr<IFriendsApplicationViewModel>* FriendsApplicationViewModel = ApplicationViewModels.Find(FriendItem->GetAppId());
		if (FriendsApplicationViewModel != nullptr &&
			(*FriendsApplicationViewModel).IsValid())
		{
			(*FriendsApplicationViewModel)->LaunchFriendApp(AdditionalCommandline);
		}

		if (OSSScheduler->GetOnlineIdentity().IsValid() &&
			OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex).IsValid())
		{
			OSSScheduler->GetAnalytics()->FireEvent_AcceptGameInvite(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), *FriendItem->GetUniqueID());
		}
		NotificationService->OnNotificationsAvailable().Broadcast(false);
	}

	virtual void SendGameInvite(const TSharedPtr<IFriendItem>& FriendItem) override
	{
		SendGameInvite(*FriendItem->GetUniqueID());
	}

	virtual bool SendPartyInvite(const FUniqueNetId& ToUser) override
	{
		bool bResult = false;

		if (CanInviteToParty())
		{
			IOnlineIdentityPtr IdentityInt = OSSScheduler->GetOnlineIdentity();
			if (IdentityInt.IsValid())
			{
				TSharedPtr<const FUniqueNetId> UserId = IdentityInt->GetUniquePlayerId(LocalControllerIndex);
				if (UserId.IsValid())
				{
					IOnlinePartyPtr PartyInt = OSSScheduler->GetPartyInterface();
					if (PartyInt.IsValid())
					{
						TSharedPtr<const FOnlinePartyId> PartyId = GetActivePartyId();
						if (PartyId.IsValid())
						{
							bResult = PartyInt->SendInvitation(*UserId, *PartyId, ToUser);
							if (bResult)
							{
								TSharedPtr<IFriendItem> Friend = FriendsService->FindUser(ToUser);
								if (Friend.IsValid())
								{
									FString MessageString = FString::Printf(*LOCTEXT("PartyInviteSent", "Party invite sent to %s").ToString(), *Friend->GetName());
									NotificationService->SendNotification(MessageString, EMessageType::GameInvite);
								}
							}
						}
					}
				}
			}
		}

		return bResult;
	}

	virtual void SendGameInvite(const FUniqueNetId& ToUser) override
	{
		if (OSSScheduler.IsValid() &&
			OSSScheduler->GetOnlineIdentity().IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(0);
			if (UserId.IsValid())
			{
				if (OnSendGameInvitationRequested().IsBound())
				{
					OnSendGameInvitationRequested().Broadcast(*UserId, ToUser);
				}
				else
				{
					if (!SendPartyInvite(ToUser))
					{
						if (OSSScheduler->GetSessionInterface().IsValid() &&
							OSSScheduler->GetSessionInterface()->GetNamedSession(GameSessionName) != nullptr)
						{
							OSSScheduler->GetSessionInterface()->SendSessionInviteToFriend(*UserId, GameSessionName, ToUser);
						}
					}
				}

				OSSScheduler->GetAnalytics()->FireEvent_SendGameInvite(*OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex), ToUser);
			}
		}
	}

	virtual void AddApplicationViewModel(const FString AppId, TSharedPtr<IFriendsApplicationViewModel> InApplicationViewModel) override
	{
		ApplicationViewModels.Add(AppId, InApplicationViewModel);
	}

	virtual void ClearApplicationViewModels() override
	{
		ApplicationViewModels.Empty();
	}

	void OnQueryUserInfoComplete(int32 LocalPlayer, bool bWasSuccessful, const TArray<TSharedRef<const FUniqueNetId>>& UserIds, const FString& ErrorStr)
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("OnQueryUserInfoComplete:  bHasOSS = %s, ReceivedGameInvites.Num() = %d, ReceivedPartyInvites.Num() = %d"), bHasOSS ? TEXT("true") : TEXT("false"), ReceivedGameInvites.Num(), ReceivedPartyInvites.Num());
		if (bHasOSS)
		{
			ProcessReceivedGameInvites();
			ReceivedGameInvites.Empty();
			ReceivedPartyInvites.Empty();
			bHasOSS = false;
			UE_LOG(LogOnline, VeryVerbose, TEXT("Releasing OSS"));
			OSSScheduler->ReleaseOSS();
		}
	}

	void RequestOSS()
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("RequestOSS:  bHasOSS = %s, ReceivedGameInvites.Num() = %d, ReceivedPartyInvites.Num() = %d"), bHasOSS ? TEXT("true") : TEXT("false"), ReceivedGameInvites.Num(), ReceivedPartyInvites.Num());
		if (ReceivedGameInvites.Num() == 1 || ReceivedPartyInvites.Num() == 1)
		{
			UE_LOG(LogOnline, VeryVerbose, TEXT("RequestOSS:  Requesting OSS"));
			OSSScheduler->RequestOSS(OnRequestOSSAcceptedDelegate);
		}
	}

	void OnRequestOSSAccepted()
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("OnRequestOSSAccepted"));
		bHasOSS = true;
		ProcessReceivedGameInvites();
		if (!RequestGameInviteUserInfo())
		{
			bHasOSS = false;
			UE_LOG(LogOnline, VeryVerbose, TEXT("Releasing OSS"));
			OSSScheduler->ReleaseOSS();
		}
	}

	bool RequestGameInviteUserInfo()
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("RequestGameInviteUserInfo"));
		bool bPending = false;

		IOnlineUserPtr UserInterface = OSSScheduler->GetUserInterface();
		IOnlineIdentityPtr IdentityInterface = OSSScheduler->GetOnlineIdentity();
		if (UserInterface.IsValid() &&
			IdentityInterface.IsValid())
		{
			TArray<TSharedRef<const FUniqueNetId>> GameInviteUserIds;
			for (auto GameInvite : ReceivedGameInvites)
			{
				GameInviteUserIds.Add(GameInvite.FromId);
			}
			for (auto PartyInvite : ReceivedPartyInvites)
			{
				UE_LOG(LogOnline, VeryVerbose, TEXT("RequestGameInviteUserInfo:  Adding lookup for %s"), *PartyInvite.FromId->ToString());
				GameInviteUserIds.Add(PartyInvite.FromId);
			}
			if (GameInviteUserIds.Num() > 0)
			{
				bool bQueryCallResult = UserInterface->QueryUserInfo(LocalControllerIndex, GameInviteUserIds);
				UE_LOG(LogOnline, VeryVerbose, TEXT("RequestGameInviteUserInfo:  bQueryCallResult=%s for %d Ids"), bQueryCallResult ? TEXT("true") : TEXT("false"), GameInviteUserIds.Num());
				bPending = true;
			}
		}

		UE_LOG(LogOnline, VeryVerbose, TEXT("RequestGameInviteUserInfo:  bPending=%s"), bPending ? TEXT("true") : TEXT("false"));
		return bPending;
	}

	void OnGameInviteReceived(const FUniqueNetId& UserId, const FUniqueNetId& FromId, const FString& AppId, const FOnlineSessionSearchResult& InviteResult)
	{
		if (OSSScheduler->GetOnlineIdentity().IsValid())
		{
			TSharedPtr<const FUniqueNetId> FromIdPtr = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(FromId.ToString());

			TSharedPtr<IFriendsApplicationViewModel>* FriendsApplicationViewModel = ApplicationViewModels.Find(AppId);
			if (AppId == GetSystemAppId() ||
				(FriendsApplicationViewModel != nullptr && (*FriendsApplicationViewModel).IsValid() && (*FriendsApplicationViewModel)->IsAppEntitlementGranted()))
			{
				if (FromIdPtr.IsValid())
				{
					ReceivedGameInvites.AddUnique(FReceivedGameInvite(FromIdPtr.ToSharedRef(), InviteResult, AppId));
					RequestOSS();
					NotificationService->OnNotificationsAvailable().Broadcast(true);
				}
			}
		}
	}

	void ProcessExistingPartyInvites()
	{
		TSharedPtr<const FUniqueNetId> LocalUserId = OSSScheduler->GetOnlineIdentity()->GetUniquePlayerId(LocalControllerIndex);
		if (LocalUserId.IsValid())
		{
			TArray<TSharedRef<IOnlinePartyJoinInfo>> PartyInvites;
			if (OSSScheduler->GetPartyInterface()->GetPendingInvites(*LocalUserId, PartyInvites))
			{
				for (const auto& PartyInvite : PartyInvites)
				{
					OnPartyInviteReceived(*LocalUserId, *PartyInvite->GetPartyId(), *PartyInvite->GetSourceUserId());
				}
			}
		}
	}

	void OnPartyInviteReceived(const FUniqueNetId& RecipientId, const FOnlinePartyId& PartyId, const FUniqueNetId& SenderId)
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  To '%s', From '%s', PartyId '%s'"), *RecipientId.ToString(), *SenderId.ToString(), *PartyId.ToString());
		if (OSSScheduler->GetPartyInterface().IsValid())
		{
			UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  Party interface valid"));
			TArray<TSharedRef<IOnlinePartyJoinInfo>> PartyInvites;
			if (OSSScheduler->GetPartyInterface()->GetPendingInvites(RecipientId, PartyInvites))
			{
				UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  %d invites"), PartyInvites.Num());
				for (auto PartyInvite : PartyInvites)
				{
					TSharedPtr<IFriendsApplicationViewModel>* FriendsApplicationViewModel = ApplicationViewModels.Find(PartyInvite->GetAppId());

					FString UserAppId = GetSystemAppId();

					const bool bAppIdsMatch = PartyInvite->GetAppId() == UserAppId;
					const bool bAppEntitlementsGranted = (FriendsApplicationViewModel != nullptr && (*FriendsApplicationViewModel).IsValid() && (*FriendsApplicationViewModel)->IsAppEntitlementGranted());
					const bool bPersistentPartyType = PartyInvite->GetPartyTypeId() == IOnlinePartySystem::GetPrimaryPartyTypeId();

					UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  Checking invite from '%s' (%s), app id '%s', local app id '%s', party is persistent %s"),
					       *PartyInvite->GetSourceUserId()->ToString(),
					       (*PartyInvite->GetSourceUserId() == SenderId) ? TEXT("this invite") : TEXT("not this invite"),
					       *PartyInvite->GetAppId(),
					       *UserAppId,
					       bPersistentPartyType ? TEXT("true") : TEXT("false"));

					if ((bAppIdsMatch || bAppEntitlementsGranted) && bPersistentPartyType)
					{
						UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  app ids match (or entitlements granted) and is persistent party"));
						if (*PartyInvite->GetSourceUserId() == SenderId)
						{
							UE_LOG(LogOnline, VeryVerbose, TEXT("OnPartyInviteReceived:  this is the invitation we are looking at"));
							TSharedPtr<const FUniqueNetId> SenderIdPtr = OSSScheduler->GetOnlineIdentity()->CreateUniquePlayerId(SenderId.ToString());
							ReceivedPartyInvites.AddUnique(FReceivedPartyInvite(SenderIdPtr.ToSharedRef(), PartyInvite));
							RequestOSS();
							NotificationService->OnNotificationsAvailable().Broadcast(true);
							break;
						}
					}
				}
			}
			else
			{
				UE_LOG(LogOnline, Warning, TEXT("OnPartyInviteReceived:  Failed to get pending invites"));
			}
		}
	}

	void OnPartyMemberJoined(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId)
	{
		TSharedPtr<FOnlinePartyMember> OnlineUser = OSSScheduler->GetPartyInterface()->GetPartyMember(LocalUserId, PartyId, MemberId);

		if (OnlineUser.IsValid())
		{
			FString Platform;
			FString DisplayName = OnlineUser->GetDisplayName(Platform);
			if (!DisplayName.IsEmpty() && !PartyMemberMap.Contains(MemberId.ToString()))
			{
				PartyMemberMap.Add(MemberId.ToString(), DisplayName);
				PartyMemberJoinedEvent.Broadcast(DisplayName);
			}
		}
	}

	void OnPartyMemberExited(const FUniqueNetId& LocalUserId, const FOnlinePartyId& PartyId, const FUniqueNetId& MemberId, const EMemberExitedReason Reason)
	{
		FString* DisplayName = PartyMemberMap.Find(MemberId.ToString());
		if (DisplayName != nullptr && !DisplayName->IsEmpty())
		{
			PartyMemberExitedEvent.Broadcast(*DisplayName, Reason);
			PartyMemberMap.Remove(MemberId.ToString());
		}
	}

	void ProcessReceivedGameInvites()
	{
		UE_LOG(LogOnline, VeryVerbose, TEXT("ProcessReceivedGameInvites:  ReceivedGameInvites.Num() = %d, ReceivedPartyInvites.Num() = %d"),
		       ReceivedGameInvites.Num(), ReceivedPartyInvites.Num());
		if (OSSScheduler->GetUserInterface().IsValid())
		{
			TArray<TSharedPtr<IFriendItem>> UpdatedGameInvites;
			for (int32 Idx = 0; Idx < ReceivedGameInvites.Num(); Idx++)
			{
				const FReceivedGameInvite& Invite = ReceivedGameInvites[Idx];

				TSharedPtr<const FUniqueNetId> MySessionId = GetGameSessionId();
				bool bMySessionValid = MySessionId.IsValid() && MySessionId->IsValid();

				if (!Invite.InviteResult->Session.SessionInfo.IsValid() ||
					(bMySessionValid && Invite.InviteResult->Session.SessionInfo->GetSessionId().ToString() == MySessionId->ToString()))
				{
					ReceivedGameInvites.RemoveAt(Idx--);
				}
				else
				{
					TSharedPtr<FOnlineUser> UserInfo;
					TSharedPtr<IFriendItem> Friend = FriendsService->FindUser(*Invite.FromId);
					TSharedPtr<FOnlineFriend> OnlineFriend;
					if (Friend.IsValid())
					{
						UserInfo = Friend->GetOnlineUser();
						OnlineFriend = Friend->GetOnlineFriend();
					}
					if (!UserInfo.IsValid())
					{
						UserInfo = OSSScheduler->GetUserInterface()->GetUserInfo(LocalControllerIndex, *Invite.FromId);
					}
					if (UserInfo.IsValid() && OnlineFriend.IsValid())
					{
						TSharedPtr<FFriendGameInviteItem> GameInvite = MakeShareable(
							new FFriendGameInviteItem(UserInfo.ToSharedRef(), Invite.InviteResult, Invite.AppId, OnlineFriend.ToSharedRef(), SharedThis(this))
						);
						PendingGameInvitesList.Add(Invite.FromId->ToString(), GameInvite);
						UpdatedGameInvites.Add(GameInvite);
						ReceivedGameInvites.RemoveAt(Idx--);
					}
				}
			}

			for (int32 Idx = 0; Idx < ReceivedPartyInvites.Num(); Idx++)
			{
				const FReceivedPartyInvite& Invite = ReceivedPartyInvites[Idx];
				TSharedPtr<FOnlineUser> UserInfo;

				UE_LOG(LogOnline, VeryVerbose, TEXT("ProcessReceivedGameInvites:  Idx=%d, Invite.FromId='%s'"), Idx, *Invite.FromId->ToString());

				UserInfo = OSSScheduler->GetUserInterface()->GetUserInfo(LocalControllerIndex, *Invite.FromId);
				if (UserInfo.IsValid())
				{
					UE_LOG(LogOnline, VeryVerbose, TEXT("ProcessReceivedGameInvites:  Have user info"));
					TSharedPtr<FFriendPartyInviteItem> PartyInvite = MakeShareable(
						new FFriendPartyInviteItem(UserInfo.ToSharedRef(), Invite.PartyJoinInfo->GetAppId(), Invite.PartyJoinInfo, SharedThis(this))
					);
					PendingGameInvitesList.Add(Invite.FromId->ToString(), PartyInvite);
					UpdatedGameInvites.Add(PartyInvite);
					ReceivedPartyInvites.RemoveAt(Idx--);

					if (!AutoAcceptPartyId.IsEmpty() && (AutoAcceptPartyId == PartyInvite->GetPartyJoinInfo()->GetPartyId()->ToString()))
					{
						AutoAcceptPartyId.Empty();

						if (PartyInvite->IsValid())
						{
							AcceptGameInvite(PartyInvite);
						}
					}
				}
				else
				{
					UE_LOG(LogOnline, VeryVerbose, TEXT("ProcessReceivedGameInvites:  Don't have user info"));
				}
			}

			if (UpdatedGameInvites.Num() > 0)
			{
				OnGameInvitesUpdated().Broadcast();
			}
			for (auto NewInvite : UpdatedGameInvites)
			{
				UE_LOG(LogOnline, VeryVerbose, TEXT("ProcessReceivedGameInvites:  Calling SendGameInviteNotification"));
				NotificationService->SendGameInviteNotification(NewInvite, OnGameInviteResponseDelegate);
			}
		}
	}

	void OnHandleGameInviteResponse(TSharedPtr<FFriendsAndChatMessage> MessageNotification, EResponseType::Type ResponseType)
	{
		TSharedPtr<IFriendItem> User = FriendsService->FindUser(MessageNotification->GetUniqueID().Get());
		if (User.IsValid())
		{
			if (ResponseType == EResponseType::Response_Accept)
			{
				AcceptGameInvite(User);
			}
			else
			{
				RejectGameInvite(User);
			}
		}
	}

	bool Tick(float Delta)
	{
		ProcessCommandLineInvites();
		return true;
	}

	void ProcessCommandLineInvites()
	{
		if (OSSScheduler->GetPartyInterface().IsValid())
		{
			TSharedPtr<IOnlinePartyJoinInfo> AutoAcceptJoinInfo = OSSScheduler->GetPartyInterface()->ConsumePendingCommandLineInvite();
			if (AutoAcceptJoinInfo.IsValid())
			{
				ReceivedPartyInvites.Add(FReceivedPartyInvite(AutoAcceptJoinInfo->GetLeaderId(), AutoAcceptJoinInfo.ToSharedRef()));
				AutoAcceptPartyId = AutoAcceptJoinInfo->GetPartyId()->ToString();
				RequestOSS();
			}
		}
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnGameInvitesUpdated, FOnGameInvitesUpdated)

	virtual FOnGameInvitesUpdated& OnGameInvitesUpdated()
	{
		return OnGameInvitesUpdatedDelegate;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, IGameAndPartyService::FOnFriendsJoinPartyEvent, FOnFriendsJoinPartyEvent)

	virtual FOnFriendsJoinPartyEvent& OnFriendsJoinParty() override
	{
		return FriendsJoinPartyEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnPartyChatChangedEvent, FOnPartyChatChangedEvent)

	virtual FOnPartyChatChangedEvent& OnPartyChatChanged() override
	{
		return PartyChatChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, IGameAndPartyService::FOnPartyMembersChangedEvent, FOnPartyMembersChangedEvent)

	virtual FOnPartyMembersChangedEvent& OnPartyMembersChanged() override
	{
		return PartyMembersChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnGameChatChangedEvent, FOnGameChatChangedEvent)

	virtual FOnGameChatChangedEvent& OnGameChatChanged() override
	{
		return GameChatChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnTeamChatChangedEvent, FOnTeamChatChangedEvent)

	virtual FOnTeamChatChangedEvent& OnTeamChatChanged() override
	{
		return TeamChatChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, IGameAndPartyService::FOnTeamMembersChangedEvent, FOnTeamMembersChangedEvent)

	virtual FOnTeamMembersChangedEvent& OnTeamMembersChanged() override
	{
		return TeamMembersChangedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnPartyMemberJoinedEvent, FOnPartyMemberJoinedEvent)

	virtual FOnPartyMemberJoinedEvent& OnPartyMemberJoined() override
	{
		return PartyMemberJoinedEvent;
	}

	DECLARE_DERIVED_EVENT(FGameAndPartyService, FGameAndPartyService::FOnPartyMemberExitedEvent, FOnPartyMemberExitedEvent)

	virtual FOnPartyMemberExitedEvent& OnPartyMemberExited() override
	{
		return PartyMemberExitedEvent;
	}

private:
	FGameAndPartyServiceImpl(const TSharedRef<FOSSScheduler>& InOSSScheduler, const TSharedRef<FFriendsService>& InFriendsService, const TSharedRef<FChatNotificationService>& InNotificationService, bool bInIsInGame)
		: OSSScheduler(InOSSScheduler)
		, FriendsService(InFriendsService)
		, NotificationService(InNotificationService)
		, bIsInGame(bInIsInGame)
		, bGameChatIsEnabled(false)
		, bPartyChatIsEnabled(false)
		, bIsTeamChatEnabled(false)
		, bIsInTeamChat(false)
		, bIsLiveStreaming(false)
		, bIsCombiningGameAndPartyChat(false)
		, bShouldPreferGameOutputForPartyChat(false)
		, LocalControllerIndex(0)
		, bHasOSS(false) {}

	TMap<FString, TSharedPtr<IFriendItem>> PendingGameInvitesList;
	TArray<FReceivedGameInvite> ReceivedGameInvites;
	TArray<FReceivedPartyInvite> ReceivedPartyInvites;
	FString AutoAcceptPartyId;
	TMap<FString, TSharedPtr<IFriendsApplicationViewModel>> ApplicationViewModels;


	FOnPartyChatChangedEvent PartyChatChangedEvent;
	FOnPartyMembersChangedEvent PartyMembersChangedEvent;
	FOnGameChatChangedEvent GameChatChangedEvent;
	FOnTeamChatChangedEvent TeamChatChangedEvent;
	FOnTeamMembersChangedEvent TeamMembersChangedEvent;
	FOnPartyMemberJoinedEvent PartyMemberJoinedEvent;
	FOnPartyMemberExitedEvent PartyMemberExitedEvent;
	FOnFriendsJoinPartyEvent FriendsJoinPartyEvent;
	FOnSessionInviteReceivedDelegate OnGameInviteReceivedDelegate;
	FOnPartyInviteReceivedDelegate OnPartyInviteReceivedDelegate;
	FOnGameInvitesUpdated OnGameInvitesUpdatedDelegate;
	IOnlineUser::FOnQueryUserMappingComplete OnQueryUserIdMappingCompleteDelegate;
	FOnQueryUserInfoCompleteDelegate OnQueryUserInfoCompleteDelegate;
	FOnPartyMemberJoinedDelegate OnPartyMemberJoinedDelegate;
	FOnPartyMemberExitedDelegate OnPartyMemberExitedDelegate;
	IChatNotificationService::FOnNotificationResponseDelegate OnGameInviteResponseDelegate;
	FOnPresenceReceivedDelegate OnPresenceReceivedCompleteDelegate;
	FOSSScheduler::FOnRequestOSSAccepted OnRequestOSSAcceptedDelegate;

	FDelegateHandle OnGameInviteReceivedDelegateHandle;
	FDelegateHandle OnPartyChatChangedDelegateHandle;
	FDelegateHandle OnGameChatChangedDelegateHandle;
	FDelegateHandle OnPartyInviteReceivedDelegateHandle;
	FDelegateHandle OnPartyMemberJoinedDelegateHandle;
	FDelegateHandle OnPartyMemberExitedDelegateHandle;
	FDelegateHandle OnPresenceReceivedCompleteDelegateHandle;
	FDelegateHandle OnQueryUserInfoCompleteDelegateHandle;
	FOnGetCharacterName GetNameDelegate;

	TSharedPtr<FOSSScheduler> OSSScheduler;
	TSharedRef<FFriendsService> FriendsService;
	TSharedPtr<class FChatNotificationService> NotificationService;
	bool bIsInGame;
	bool bGameChatIsEnabled;
	FChatRoomId PartyChatRoomID;
	TArray<TSharedPtr<IFriendItem>> PartyMembers;
	bool bPartyChatIsEnabled;
	FChatRoomId TeamChatRoomID;
	TArray<TSharedPtr<IFriendItem>> TeamMembers;
	bool bIsTeamChatEnabled;
	bool bIsInTeamChat;
	bool bIsLiveStreaming;
	bool bIsCombiningGameAndPartyChat;
	bool bShouldPreferGameOutputForPartyChat;
	int32 LocalControllerIndex;

	bool bHasOSS;

	FTickerDelegate UpdatePartyTickerDelegate;
	FDelegateHandle UpdatePartyTickerDelegateHandle;

	TMap<FString, FString> PartyMemberMap;

	friend FGameAndPartyServiceFactory;
};

TSharedRef<FGameAndPartyService> FGameAndPartyServiceFactory::Create(const TSharedRef<FOSSScheduler>& OSSScheduler, const TSharedRef<FFriendsService>& FriendsService, const TSharedRef<FChatNotificationService>& NotificationService, bool bIsInGame)
{
	TSharedRef<FGameAndPartyServiceImpl> GamePartyService(new FGameAndPartyServiceImpl(OSSScheduler, FriendsService, NotificationService, bIsInGame));
	return GamePartyService;
}

#undef LOCTEXT_NAMESPACE
