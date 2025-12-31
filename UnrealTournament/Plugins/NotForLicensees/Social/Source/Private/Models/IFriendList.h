// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class IFriendList
{
public:
	virtual ~IFriendList() {}

	virtual int32 GetFriendList(TArray<TSharedPtr<class FFriendViewModel>>& OutFriendsList) = 0;

	virtual bool IsFilterSet() { return false; };

	virtual void SetListFilter(const FText& CommentText) {};

	DECLARE_EVENT(IFriendList, FFriendsListUpdated)

	virtual FFriendsListUpdated& OnFriendsListUpdated() = 0;

protected:
	struct FCompareGroupByName
	{
		FORCEINLINE bool operator()(const TSharedPtr<IFriendItem> A, const TSharedPtr<IFriendItem> B) const
		{
			check(A.IsValid());
			check(B.IsValid());
			return (A->GetName() < B->GetName());
		}
	};

	struct FCompareGroupByGame
	{
		FCompareGroupByGame(FString InCurrentGameID)
			: CurrentGameID(InCurrentGameID) {}

		virtual ~FCompareGroupByGame() {}

		FORCEINLINE bool operator()(const TSharedPtr<IFriendItem> A, const TSharedPtr<IFriendItem> B) const
		{
			check(A.IsValid());
			check(B.IsValid());
			FString AppIDA = A->GetAppId();
			FString AppIDB = B->GetAppId();

			if (AppIDA == AppIDB)
			{
				return (A->GetName() < B->GetName());
			}

			if (AppIDA == TEXT("launcher"))
			{
				return false;
			}
			if (AppIDB == TEXT("launcher"))
			{
				return true;
			}

			if (AppIDA == CurrentGameID)
			{
				return true;
			}

			return (AppIDA < AppIDB);
		}

		FString CurrentGameID;
	};

	struct FCompareGroupByLastSeen
	{
		FORCEINLINE bool operator()(const TSharedPtr<IFriendItem> A, const TSharedPtr<IFriendItem> B) const
		{
			check(A.IsValid());
			check(B.IsValid());
			return (A->GetLastSeen() > B->GetLastSeen());
		}
	};
};

class IFriendListFactory
{
public:
	virtual TSharedRef<IFriendList> Create(EFriendsDisplayLists::Type ListType) = 0;

	virtual TSharedRef<IFriendList> Create(TSharedRef<class IClanInfo> ClanInfo) = 0;
};

FACTORY(TSharedRef< IFriendListFactory >, FFriendListFactory,
        const TSharedRef<class IFriendViewModelFactory>& FriendViewModelFactory,
        const TSharedRef<class FFriendsService>& FriendsService,
        const TSharedRef<class FGameAndPartyService>& GamePartyInviteService,
        const TSharedRef<class FChatSettingsService>& SettingsService);
