#pragma once

#include "GameServiceMcp.h"
#include "OnlineGroupsInterface.h"

class FOnlineGroupsMcp : public IOnlineGroups, public FGameServiceMcp, public TSharedFromThis<FOnlineGroupsMcp, ESPMode::ThreadSafe>
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineGroupsMcp(FOnlineSubsystemMcp* InSubsystem) : FGameServiceMcp(InSubsystem, TEXT("TODO")) {}

	/**
	* Destructor
	*/
	virtual ~FOnlineGroupsMcp() override {}

	virtual void CreateGroup(const FUniqueNetId& ContextUserId, const FGroupDisplayInfo& GroupInfo, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::CreateGroup is not implemented"));
	}

	virtual void FindGroups(const FUniqueNetId& ContextUserId, const FGroupSearchOptions& SearchOptions, const FOnFindGroupsCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::FindGroups is not implemented"));
	}

	virtual void QueryGroupInfo(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryGroupInfo is not implemented"));
	}

	virtual TSharedPtr<const IGroupInfo> GetCachedGroupInfo(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedGroupInfo is not implemented"));
		return nullptr;
	}

	virtual void JoinGroup(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::JoinGroup is not implemented"));
	}

	virtual void LeaveGroup(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::LeaveGroup is not implemented"));
	}

	virtual void CancelRequest(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::CancelRequest is not implemented"));
	}

	virtual void AcceptInvite(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::AcceptInvite is not implemented"));
	}

	virtual void DeclineInvite(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::DeclineInvite is not implemented"));
	}

	virtual void QueryGroupRoster(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryGroupRoster is not implemented"));
	}

	virtual TSharedPtr<const IGroupRoster> GetCachedGroupRoster(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedGroupRoster is not implemented"));
		return nullptr;
	}

	virtual void QueryUserMembership(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryUserMembership is not implemented"));
	}

	virtual TSharedPtr<const IUserMembership> GetCachedUserMembership(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedUserMembership is not implemented"));
		return nullptr;
	}

	virtual void QueryOutgoingApplications(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryOutgoingApplications is not implemented"));
	}

	virtual TSharedPtr<const IApplications> GetCachedApplications(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedApplications is not implemented"));
		return nullptr;
	}

	virtual void QueryOutgoingInvitations(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryOutgoingInvitations is not implemented"));
	}

	virtual void QueryIncomingInvitations(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryIncomingInvitations is not implemented"));
	}

	virtual TSharedPtr<const IInvitations> GetCachedInvitations(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedInvitations is not implemented"));
		return nullptr;
	}

	virtual void UpdateGroupInfo(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FGroupDisplayInfo& GroupInfo, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::UpdateGroupInfo is not implemented"));
	}

	virtual void AcceptUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::AcceptUser is not implemented"));
	}

	virtual void DeclineUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::DeclineUser is not implemented"));
	}

	virtual void InviteUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, bool bAllowBlocked, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::InviteUser is not implemented"));
	}

	virtual void InviteUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::InviteUser is not implemented"));
	}

	virtual void CancelInvite(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::CancelInvite is not implemented"));
	}

	virtual void RemoveUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::RemoveUser is not implemented"));
	}

	virtual void PromoteUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::PromoteUser is not implemented"));
	}

	virtual void DemoteUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::DemoteUser is not implemented"));
	}

	virtual void BlockUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::BlockUser is not implemented"));
	}

	virtual void UnblockUser(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::UnblockUser is not implemented"));
	}

	virtual void QueryGroupInvites(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryGroupInvites is not implemented"));
	}

	virtual TSharedPtr<const IGroupInvites> GetCachedGroupInvites(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedGroupInvites is not implemented"));
		return nullptr;
	}

	virtual void QueryGroupRequests(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryGroupRequests is not implemented"));
	}

	virtual TSharedPtr<const IGroupRequests> GetCachedGroupRequests(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedGroupRequests is not implemented"));
		return nullptr;
	}

	virtual void QueryGroupBlacklist(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryGroupBlacklist is not implemented"));
	}

	virtual TSharedPtr<const IGroupBlacklist> GetCachedGroupBlacklist(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedGroupBlacklist is not implemented"));
		return nullptr;
	}

	virtual void QueryIncomingApplications(const FUniqueNetId& ContextUserId, const FUniqueNetId& UserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryIncomingApplications is not implemented"));
	}

	virtual void QueryConfigHeadcount(const FUniqueNetId& ContextUserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryConfigHeadcount is not implemented"));
	}

	virtual void QueryConfigMembership(const FUniqueNetId& ContextUserId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::QueryConfigMembership is not implemented"));
	}

	virtual TSharedPtr<const FGroupConfigEntryInt> GetCachedConfigInt(const FString& Key) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetCachedConfigInt is not implemented"));
		return nullptr;
	}

	virtual void TransferGroup(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FUniqueNetId& NewOwnerId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::TransferGroup is not implemented"));
	}

	virtual void DeleteGroup(const FUniqueNetId& ContextUserId, const FUniqueNetId& GroupId, const FOnGroupsRequestCompleted& OnCompleted) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::DeleteGroup is not implemented"));
	}

	virtual void SetNamespace(const FString& Ns) override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::SetNamespace is not implemented"));
	}

	virtual const FString& GetNamespace() const override
	{
		UE_LOG_ONLINE(Warning, TEXT("FOnlineGroupsMcp::GetNamespace is not implemented"));
		static FString EmptyString;
		return EmptyString;
	}
};
