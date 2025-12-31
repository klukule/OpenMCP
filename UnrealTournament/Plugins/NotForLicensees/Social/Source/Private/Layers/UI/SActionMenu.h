// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

DECLARE_DELEGATE_RetVal(bool, FIsMenuOpen);

class FFriendViewModel;
class FFriendContainerViewModel;

class SActionMenu : public SUserWidget
{
public:
	class FActionData
	{
	public:
		FActionData(EFriendActionType::Type InActionType, const FText& InEntryText, const FSlateBrush* InEntryIcon, const FName& InButtonTag, bool InIsEnabled, bool InIsVisibleOffline)
			: ActionType(InActionType)
			, EntryText(InEntryText)
			, EntryIcon(InEntryIcon)
			, bIsEnabled(InIsEnabled)
			, ButtonTag(InButtonTag)
			, bIsVisibleOffline(InIsVisibleOffline) {}

		EFriendActionType::Type ActionType;

		FText EntryText;

		const FSlateBrush* EntryIcon;

		bool bIsEnabled;

		FName ButtonTag;

		bool bIsVisibleOffline;
	};

	class FActionsArray : public TArray<FActionData>
	{
	public:
		FActionsArray& operator +(const FActionData& TabData)
		{
			Add(TabData);
			return *this;
		}

		FActionsArray& AddItem(EFriendActionType::Type InActionType, const FText& InEntryText, const FSlateBrush* InEntryIcon, const FName& InButtonTag, bool InIsEnabled = true, bool InIsVisibleOffline = false)
		{
			return operator+(FActionData(InActionType, InEntryText, InEntryIcon, InButtonTag, InIsEnabled, InIsVisibleOffline));
		}
	};

	SLATE_USER_ARGS(SActionMenu) {}
		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& InFontService, const TSharedPtr<FFriendContainerViewModel> ContainerViewModel = nullptr) {}

	virtual void SetFriendViewModel(const TSharedRef<FFriendViewModel>& FriendViewModel) = 0;
	virtual void PlayIntroAnim() = 0;
	virtual float GetMenuWidth() const = 0;
};
