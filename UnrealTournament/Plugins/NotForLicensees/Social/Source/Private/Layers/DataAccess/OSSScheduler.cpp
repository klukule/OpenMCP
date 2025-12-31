// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "OSSScheduler.h"
#include "OnlineSubsystemNames.h"
#include "PartyMemberItem.h"

#include "FriendsAndChatAnalytics.h"

const float CHAT_ANALYTICS_INTERVAL = 5 * 60.0f;

class FOSSSchedulerImpl
	: public FOSSScheduler
{
public:
	virtual void Login(IOnlineSubsystem* InOnlineSub, IOnlineSubsystem* InOnlineSubExternal, const FLoginOptions& InOptions) override
	{
		Logout();

		Options = InOptions;
		OnlineSub = InOnlineSub != nullptr ? InOnlineSub : IOnlineSubsystem::Get(MCP_SUBSYSTEM);
		OnlineSubExternal = InOnlineSubExternal != nullptr ? InOnlineSubExternal : IOnlineSubsystem::GetByPlatform(false);

		if (OnlineSub != nullptr &&
			OnlineSub->GetUserInterface().IsValid() &&
			OnlineSub->GetIdentityInterface().IsValid())
		{
			OnlineIdentity = OnlineSub->GetIdentityInterface();
			OnPresenceUpdatedCompleteDelegate = IOnlinePresence::FOnPresenceTaskCompleteDelegate::CreateSP(this, &FOSSSchedulerImpl::OnPresenceUpdated);
		}

		if (UpdateFriendsTickerDelegate.IsBound() == false)
		{
			UpdateFriendsTickerDelegate = FTickerDelegate::CreateSP(this, &FOSSSchedulerImpl::Tick);
		}

		UpdateFriendsTickerDelegateHandle = FTicker::GetCoreTicker().AddTicker(UpdateFriendsTickerDelegate);
	}

	virtual void Logout() override
	{
		OnlineSub = nullptr;
		OnlineIdentity = nullptr;
		Analytics->FireEvent_FlushChatStats();

		bOSSInUse = false;
		RequestDelegates.Empty();
		Options = FLoginOptions();

		if (UpdateFriendsTickerDelegate.IsBound())
		{
			FTicker::GetCoreTicker().RemoveTicker(UpdateFriendsTickerDelegateHandle);
		}
	}

	bool IsLoggedIn() const override
	{
		return OnlineSub != nullptr && OnlineIdentity.IsValid();
	}

	void SetOnline() override
	{
		SetUserIsOnline(EOnlinePresenceState::Online);
	}

	void SetAway() override
	{
		SetUserIsOnline(EOnlinePresenceState::Away);
	}

	bool CanChatOnline() const override
	{
		return !Options.bChatRestricted;
	}

	bool UgcAllowed() const override
	{
		return !Options.bUgcRestricted;
	}

	virtual EOnlinePresenceState::Type GetOnlineStatus() const override
	{
		if (OnlineSub != nullptr &&
			OnlineIdentity.IsValid())
		{
			TSharedPtr<FOnlineUserPresence> Presence;
			TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				OnlineSub->GetPresenceInterface()->GetCachedPresence(*UserId, Presence);
				if (Presence.IsValid())
				{
					return Presence->Status.State;
				}
			}
		}
		return EOnlinePresenceState::Offline;
	}

	virtual FString GetUserAppId() const override
	{
		FString Result;
		if (OnlineSub != nullptr &&
			OnlineIdentity.IsValid())
		{
			TSharedPtr<FOnlineUserPresence> Presence;
			TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				GetPresenceInterface()->GetCachedPresence(*UserId, Presence);
				if (Presence.IsValid())
				{
					const FVariantData* AppId = Presence->Status.Properties.Find(DefaultAppIdKey);
					const FVariantData* OverrideAppId = Presence->Status.Properties.Find(OverrideAppIdKey);
					if (OverrideAppId != nullptr && OverrideAppId->GetType() == EOnlineKeyValuePairDataType::String)
					{
						OverrideAppId->GetValue(Result);
					}
					else if (AppId != nullptr && AppId->GetType() == EOnlineKeyValuePairDataType::String)
					{
						AppId->GetValue(Result);
					}
				}
			}
		}
		return Result;
	}

	virtual FString GetSystemAppId() const override
	{
		if (OnlineSub != nullptr)
		{
			return OnlineSub->GetAppId();
		}
		return FString("");
	}

	virtual FString GetPlayerNickname(const FUniqueNetId& LocalUserId) const override
	{
		if (OnlineSubExternal)
		{
			FPlatformUserId PlatformUserId = GetOnlineIdentity()->GetPlatformUserIdFromUniqueNetId(LocalUserId);
			if (PlatformUserId != PLATFORMUSERID_NONE)
			{
				IOnlineIdentityPtr OnlineIdentityInt = OnlineSubExternal->GetIdentityInterface();
				if (OnlineIdentityInt.IsValid())
				{
					FString PlayerNickname = OnlineIdentityInt->GetPlayerNickname(PlatformUserId);
					if (!PlayerNickname.IsEmpty())
					{
						return PlayerNickname;
					}
				}
			}
		}
		return GetOnlineIdentity()->GetPlayerNickname(Options.LocalUserIdx);
	}

	virtual FString GetPlatformAuthType() const override
	{
		FString AuthName;
		if (OnlineSubExternal)
		{
			IOnlineIdentityPtr IdentityInt = OnlineSubExternal->GetIdentityInterface();
			if (IdentityInt.IsValid())
			{
				AuthName = IdentityInt->GetAuthType();
			}
		}
		return AuthName;
	}

	virtual TSharedPtr<class FFriendsAndChatAnalytics> GetAnalytics() const override
	{
		return Analytics;
	}

	virtual IOnlineFriendsPtr GetFriendsInterface() const override
	{
		return OnlineSub ? OnlineSub->GetFriendsInterface() : nullptr;
	}

	virtual IOnlineUserPtr GetUserInterface() const override
	{
		return OnlineSub ? OnlineSub->GetUserInterface() : nullptr;
	}

	virtual IOnlineIdentityPtr GetOnlineIdentity() const override
	{
		return OnlineIdentity;
	}

	virtual IOnlinePartyPtr GetPartyInterface() const override
	{
		return OnlineSub ? OnlineSub->GetPartyInterface() : nullptr;
	}

	virtual IOnlineSessionPtr GetSessionInterface() const override
	{
		return OnlineSub ? OnlineSub->GetSessionInterface() : nullptr;
	}

	virtual IOnlinePresencePtr GetPresenceInterface() const override
	{
		return OnlineSub ? OnlineSub->GetPresenceInterface() : nullptr;
	}

	virtual IOnlineChatPtr GetChatInterface() const override
	{
		return OnlineSub ? OnlineSub->GetChatInterface() : nullptr;
	}

	virtual IOnlineSubsystem* GetExternalOSS() const override
	{
		return OnlineSubExternal;
	}

	virtual void SetUserIsOnline(EOnlinePresenceState::Type OnlineState) override
	{
		if (OnlineSub != nullptr &&
			OnlineIdentity.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				TSharedPtr<FOnlineUserPresence> CurrentPresence;
				OnlineSub->GetPresenceInterface()->GetCachedPresence(*UserId, CurrentPresence);
				FOnlineUserPresenceStatus NewStatus;
				if (CurrentPresence.IsValid())
				{
					NewStatus = CurrentPresence->Status;
				}
				NewStatus.State = OnlineState;
				OnlineSub->GetPresenceInterface()->SetPresence(*UserId, NewStatus, OnPresenceUpdatedCompleteDelegate);
			}
		}
	}

	virtual void SetOverridePresence(const FString& PresenceID) override
	{
		if (OnlineSub != nullptr &&
			OnlineIdentity.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				TSharedPtr<FOnlineUserPresence> CurrentPresence;
				OnlineSub->GetPresenceInterface()->GetCachedPresence(*UserId, CurrentPresence);
				FOnlineUserPresenceStatus NewStatus;
				if (CurrentPresence.IsValid())
				{
					NewStatus = CurrentPresence->Status;
				}

				NewStatus.State = EOnlinePresenceState::Online;

				FVariantData ClientIdProp;
				ClientIdProp.SetValue(PresenceID);
				NewStatus.Properties.Add(OverrideAppIdKey, ClientIdProp);
				OnlineSub->GetPresenceInterface()->SetPresence(*UserId, NewStatus, OnPresenceUpdatedCompleteDelegate);
			}
		}
	}

	void ClearOverridePresence() override
	{
		if (OnlineSub != nullptr &&
			OnlineIdentity.IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = OnlineIdentity->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				TSharedPtr<FOnlineUserPresence> CurrentPresence;
				OnlineSub->GetPresenceInterface()->GetCachedPresence(*UserId, CurrentPresence);
				FOnlineUserPresenceStatus NewStatus;
				if (CurrentPresence.IsValid())
				{
					CurrentPresence->Status.Properties.Remove(OverrideAppIdKey);
					NewStatus = CurrentPresence->Status;
				}

				NewStatus.State = EOnlinePresenceState::Online;
				OnlineSub->GetPresenceInterface()->SetPresence(*UserId, NewStatus, OnPresenceUpdatedCompleteDelegate);
			}
		}
	}

	virtual TSharedPtr<const FUniqueNetId> GetGameSessionId() const override
	{
		if (GetOnlineIdentity().IsValid() && GetSessionInterface().IsValid())
		{
			const FNamedOnlineSession* GameSession = GetSessionInterface()->GetNamedSession(GameSessionName);
			if (GameSession != nullptr)
			{
				TSharedPtr<FOnlineSessionInfo> UserSessionInfo = GameSession->SessionInfo;
				if (UserSessionInfo.IsValid())
				{
					return GetOnlineIdentity()->CreateUniquePlayerId(UserSessionInfo->GetSessionId().ToString());
				}
			}
		}
		return nullptr;
	}

	virtual bool IsFriendInSameSession(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		TSharedPtr<const FUniqueNetId> MySessionId = GetGameSessionId();
		bool bMySessionValid = MySessionId.IsValid() && MySessionId->IsValid();

		TSharedPtr<const FUniqueNetId> FriendSessionId = FriendItem->GetGameSessionId();
		bool bFriendSessionValid = FriendSessionId.IsValid() && FriendSessionId->IsValid();

		return (bMySessionValid && bFriendSessionValid && (*FriendSessionId == *MySessionId));
	}

	virtual bool IsFriendInSameParty(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		if (GetOnlineIdentity().IsValid() && GetPartyInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = GetOnlineIdentity()->GetUniquePlayerId(Options.LocalUserIdx);
			if (LocalUserId.IsValid())
			{
				IOnlinePartyPtr PartyInt = GetPartyInterface();
				if (PartyInt.IsValid())
				{
					TArray<TSharedRef<const FOnlinePartyId>> JoinedParties;
					if (PartyInt->GetJoinedParties(*LocalUserId, JoinedParties))
					{
						if (JoinedParties.Num() > 0)
						{
							TSharedPtr<IOnlinePartyJoinInfo> FriendPartyJoinInfo = GetPartyJoinInfo(FriendItem);
							if (FriendPartyJoinInfo.IsValid())
							{
								for (auto PartyId : JoinedParties)
								{
									if (*PartyId == *FriendPartyJoinInfo->GetPartyId())
									{
										return true;
									}
								}
							}
							else
							{
								TSharedRef<const FUniqueNetId> FriendUserId = FriendItem->GetUniqueID();
								for (auto PartyId : JoinedParties)
								{
									TSharedPtr<FOnlinePartyMember> PartyMemberId = PartyInt->GetPartyMember(*LocalUserId, *PartyId, *FriendUserId);
									if (PartyMemberId.IsValid())
									{
										return true;
									}
								}
							}
						}
					}
				}
			}
		}

		return false;
	}

	virtual bool IsChatAllowed(const FUniqueNetId& RecipientId) const override
	{
		if (GetOnlineIdentity().IsValid() && GetChatInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = GetOnlineIdentity()->GetUniquePlayerId(Options.LocalUserIdx);
			if (LocalUserId.IsValid())
			{
				return GetChatInterface()->IsChatAllowed(*LocalUserId, RecipientId);
			}
		}
		return false;
	}

	virtual TSharedPtr<IOnlinePartyJoinInfo> GetPartyJoinInfo(const TSharedPtr<const IFriendItem>& FriendItem) const override
	{
		TSharedPtr<IOnlinePartyJoinInfo> Result;

		if (GetOnlineIdentity().IsValid() && GetPartyInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> UserId = GetOnlineIdentity()->GetUniquePlayerId(Options.LocalUserIdx);
			if (UserId.IsValid())
			{
				TArray<TSharedRef<IOnlinePartyJoinInfo>> PartyInvites;
				GetPartyInterface()->GetPendingInvites(*UserId, PartyInvites);
				for (const auto& PartyInvite : PartyInvites)
				{
					if (*PartyInvite->GetSourceUserId() == *FriendItem->GetUniqueID())
					{
						Result = PartyInvite;
						break;
					}
				}

				if (!Result.IsValid())
				{
					Result = GetPartyInterface()->GetAdvertisedParty(*UserId, *FriendItem->GetUniqueID(), IOnlinePartySystem::GetPrimaryPartyTypeId());
				}
			}
		}
		return Result;
	}

	virtual void EnumerateTeamMembers(FChatRoomId ChatRoomID, TArray<TSharedPtr<IFriendItem>>& MemberIds) const override
	{
		if (GetOnlineIdentity().IsValid() && GetChatInterface().IsValid())
		{
			TSharedPtr<const FUniqueNetId> LocalUserId = GetOnlineIdentity()->GetUniquePlayerId(Options.LocalUserIdx);
			if (LocalUserId.IsValid())
			{
				IOnlineChatPtr OnlineChat = GetChatInterface();
				TArray<TSharedRef<FChatRoomMember>> ChatroomMembers;
				OnlineChat->GetMembers(*LocalUserId, ChatRoomID, ChatroomMembers);
				for (const auto& PartyMember : ChatroomMembers)
				{
					MemberIds.Add(MakeShareable(new FPartyMemberItem(PartyMember)));
				}
			}
		}
	}

	void OnPresenceUpdated(const FUniqueNetId& UserId, const bool bWasSuccessful) {}

	virtual void RequestOSS(FOnRequestOSSAccepted OnRequestOSSAcceptedDelegate) override
	{
		RequestDelegates.Add(OnRequestOSSAcceptedDelegate);
	}

	virtual void ReleaseOSS() override
	{
		bOSSInUse = false;
	}

	bool Tick(float Delta)
	{
		FlushChatAnalyticsCountdown -= Delta;
		if (FlushChatAnalyticsCountdown <= 0)
		{
			Analytics->FireEvent_FlushChatStats();
			FlushChatAnalyticsCountdown = CHAT_ANALYTICS_INTERVAL;
		}
		ProcessOSSRequests();
		return true;
	}

	void ProcessOSSRequests()
	{
		if (!bOSSInUse && RequestDelegates.Num() > 0)
		{
			bOSSInUse = true;
			RequestDelegates[0].ExecuteIfBound();
			RequestDelegates.RemoveAt(0);
		}
	}

private:
	FOSSSchedulerImpl(TSharedPtr<FFriendsAndChatAnalytics> InAnalytics)
		: OnlineIdentity(nullptr)
		, OnlineSub(nullptr)
		, OnlineSubExternal(nullptr)
		, Analytics(InAnalytics)
		, bOSSInUse(false)
		, FlushChatAnalyticsCountdown(CHAT_ANALYTICS_INTERVAL) {}

	IOnlineIdentityPtr OnlineIdentity;
	IOnlineSubsystem* OnlineSub;
	IOnlineSubsystem* OnlineSubExternal;

	IOnlinePresence::FOnPresenceTaskCompleteDelegate OnPresenceUpdatedCompleteDelegate;

	TSharedPtr<FFriendsAndChatAnalytics> Analytics;

	TArray<FOnRequestOSSAccepted> RequestDelegates;
	bool bOSSInUse;

	FTickerDelegate UpdateFriendsTickerDelegate;
	FDelegateHandle UpdateFriendsTickerDelegateHandle;
	float FlushChatAnalyticsCountdown;

	FLoginOptions Options;

	friend FOSSSchedulerFactory;
};

TSharedRef<FOSSScheduler> FOSSSchedulerFactory::Create(TSharedPtr<FFriendsAndChatAnalytics> Analytics)
{
	TSharedRef<FOSSSchedulerImpl> OSSScheduler(new FOSSSchedulerImpl(Analytics));
	return OSSScheduler;
}
