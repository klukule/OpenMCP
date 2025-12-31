// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "SocialListStyle.generated.h"

USTRUCT()
struct SOCIAL_API FSocialListStyle
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle GlobalChatButtonStyle;

	FSocialListStyle& SetGlobalChatButtonStyle(const FButtonStyle& Value)
	{
		GlobalChatButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush GlobalChatIcon;

	FSocialListStyle& SetGlobalChatIcon(const FSlateBrush& Value)
	{
		GlobalChatIcon = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle FriendItemButtonStyle;

	FSocialListStyle& SetFriendItemButtonStyle(const FButtonStyle& Value)
	{
		FriendItemButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle ConfirmButtonStyle;

	FSocialListStyle& SetConfirmationButtonStyle(const FButtonStyle& Value)
	{
		ConfirmButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle CancelButtonStyle;

	FSocialListStyle& SetCancelButtonStyle(const FButtonStyle& Value)
	{
		CancelButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor ButtonContentColor;

	FSocialListStyle& SetButtonContentColor(const FSlateColor& Value)
	{
		ButtonContentColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor ButtonHoverContentColor;

	FSocialListStyle& SetButtonHoverContentColor(const FSlateColor& Value)
	{
		ButtonHoverContentColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ActionMenuArrowBrush;

	FSocialListStyle& SetActionMenuArrowBrush(const FSlateBrush& Value)
	{
		ActionMenuArrowBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ActionMenuArrowRightBrush;

	FSocialListStyle& SetActionMenuArrowRightBrush(const FSlateBrush& Value)
	{
		ActionMenuArrowRightBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateColor ActionMenuBackgroundColor;

	FSocialListStyle& SetActionMenuBackgroundColor(const FSlateColor& Value)
	{
		ActionMenuBackgroundColor = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ToolTipArrowBrush;

	FSocialListStyle& SetToolTipArrowBrush(const FSlateBrush& Value)
	{
		ToolTipArrowBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle BackButtonStyle;

	FSocialListStyle& SetBackButtonStyle(const FButtonStyle& Value)
	{
		BackButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle HeaderButtonStyle;

	FSocialListStyle& SetHeaderButtonStyle(const FButtonStyle& Value)
	{
		HeaderButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FButtonStyle FriendListActionButtonStyle;

	FSocialListStyle& SetFriendListActionButtonStyle(const FButtonStyle& Value)
	{
		FriendListActionButtonStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush AddFriendButtonContentBrush;

	FSocialListStyle& SetAddFriendButtonContentBrush(const FSlateBrush& Value)
	{
		AddFriendButtonContentBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush StatusIconBrush;

	FSocialListStyle& SetStatusIconBrush(const FSlateBrush& Value)
	{
		StatusIconBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush PCIconBrush;

	FSocialListStyle& SetPCIconBrush(const FSlateBrush& Value)
	{
		PCIconBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ConsoleIconBrush;

	FSocialListStyle& SetConsoleIconBrush(const FSlateBrush& Value)
	{
		ConsoleIconBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush EpicIconBrush;

	FSocialListStyle& SetEpicIconBrush(const FSlateBrush& Value)
	{
		EpicIconBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush FriendImageBrush;

	FSocialListStyle& SetFriendImageBrush(const FSlateBrush& Value)
	{
		FriendImageBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush OfflineBrush;

	FSocialListStyle& SetOfflineBrush(const FSlateBrush& Value)
	{
		OfflineBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush OnlineBrush;

	FSocialListStyle& SetOnlineBrush(const FSlateBrush& Value)
	{
		OnlineBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush AwayBrush;

	FSocialListStyle& SetAwayBrush(const FSlateBrush& Value)
	{
		AwayBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SpectateBrush;

	FSocialListStyle& SetSpectateBrush(const FSlateBrush& Value)
	{
		SpectateBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush FriendsContainerBackground;

	FSocialListStyle& SetFriendsContainerBackgroundBrush(const FSlateBrush& Value)
	{
		FriendsContainerBackground = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush FriendsListBackground;

	FSocialListStyle& SetFriendsListBackground(const FSlateBrush& Value)
	{
		FriendsListBackground = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FEditableTextBoxStyle AddFriendEditableTextStyle;

	FSocialListStyle& SetAddFriendEditableTextStyle(const FEditableTextBoxStyle& Value)
	{
		AddFriendEditableTextStyle = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FVector2D UserPresenceImageSize;

	FSocialListStyle& SetUSerPresenceImageSize(const FVector2D& Value)
	{
		UserPresenceImageSize = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush BackBrush;

	FSocialListStyle& SetBackBrush(const FSlateBrush& Value)
	{
		BackBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SelectedOptionBrush;

	FSocialListStyle& SetSelectedOption(const FSlateBrush& Value)
	{
		SelectedOptionBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SettingsBrush;

	FSocialListStyle& SetSettingsBrush(const FSlateBrush& Value)
	{
		SettingsBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SeperatorBrush;

	FSocialListStyle& SetSpectatorBrush(const FSlateBrush& Value)
	{
		SeperatorBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush PresenceSeperatorBrush;

	FSocialListStyle& SetSPresenceSeparator(const FSlateBrush& Value)
	{
		PresenceSeperatorBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush FontSizeBrush;

	FSocialListStyle& SetFontSizeBrush(const FSlateBrush& Value)
	{
		FontSizeBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush SearchBrush;

	FSocialListStyle& SetSearchBrush(const FSlateBrush& Value)
	{
		SearchBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin BackButtonMargin;

	FSocialListStyle& SetBackButtonMargin(const FMargin& Value)
	{
		BackButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin HeaderButtonMargin;

	FSocialListStyle& SetHeaderButtonMargin(const FMargin& Value)
	{
		HeaderButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendsListMargin;

	FSocialListStyle& SetFriendsListMargin(const FMargin& Value)
	{
		FriendsListMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin BackButtonContentMargin;

	FSocialListStyle& SetBackButtonContentMargin(const FMargin& Value)
	{
		BackButtonContentMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendsListNoFriendsMargin;

	FSocialListStyle& SetFriendsListNoFriendsMargin(const FMargin& Value)
	{
		FriendsListNoFriendsMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendsListHeaderMargin;

	FSocialListStyle& SetFriendsListHeaderMargin(const FMargin& Value)
	{
		FriendsListHeaderMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendsListHeaderCountMargin;

	FSocialListStyle& SetFriendsListHeaderCountMargin(const FMargin& Value)
	{
		FriendsListHeaderCountMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin HeaderButtonContentMargin;

	FSocialListStyle& SetHeaderButtonContentMargin(const FMargin& Value)
	{
		HeaderButtonContentMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendItemMargin;

	FSocialListStyle& SetFriendItemMargin(const FMargin& Value)
	{
		FriendItemMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendItemStatusMargin;

	FSocialListStyle& SetFriendItemStatusMargin(const FMargin& Value)
	{
		FriendItemStatusMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendTipStatusMargin;

	FSocialListStyle& SetFriendTipStatusMargin(const FMargin& Value)
	{
		FriendTipStatusMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendItemPresenceMargin;

	FSocialListStyle& SetFriendItemPresenceMargin(const FMargin& Value)
	{
		FriendItemPresenceMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendItemPlatformMargin;

	FSocialListStyle& SetFriendItemPlatformMargin(const FMargin& Value)
	{
		FriendItemPlatformMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendItemTextScrollerMargin;

	FSocialListStyle& SetFriendItemTextScrollerMargin(const FMargin& Value)
	{
		FriendItemTextScrollerMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ConfirmationBorderMargin;

	FSocialListStyle& SetConfirmationBorderMargin(const FMargin& Value)
	{
		ConfirmationBorderMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ConfirmationButtonMargin;

	FSocialListStyle& SetConfirmationButtonMargin(const FMargin& Value)
	{
		ConfirmationButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ConfirmationButtonContentMargin;

	FSocialListStyle& SetConfirmationButtonContentMargin(const FMargin& Value)
	{
		ConfirmationButtonContentMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin NoneFriendContentMargin;

	FSocialListStyle& SetNoneFriendContentMargin(const FMargin& Value)
	{
		NoneFriendContentMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float NoneFriendContentHeight;

	FSocialListStyle& SetNoneFriendContentHeight(const float& Value)
	{
		NoneFriendContentHeight = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float NoneFriendIconWidth;

	FSocialListStyle& SetNoneFriendIconWidth(const float& Value)
	{
		NoneFriendIconWidth = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuBackIconMargin;

	FSocialListStyle& SetSubMenuBackIconMargin(const FMargin& Value)
	{
		SubMenuBackIconMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuPageIconMargin;

	FSocialListStyle& SetSubMenuPageIconMargin(const FMargin& Value)
	{
		SubMenuPageIconMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin RadioSettingTitleMargin;

	FSocialListStyle& SetRadioSettingTitleMargin(const FMargin& Value)
	{
		RadioSettingTitleMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuSearchIconMargin;

	FSocialListStyle& SetSubMenuSearchIconMargin(const FMargin& Value)
	{
		SubMenuSearchIconMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuSearchTextMargin;

	FSocialListStyle& SetSubMenuSearchTextMargin(const FMargin& Value)
	{
		SubMenuSearchTextMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuBackButtonMargin;

	FSocialListStyle& SetSubMenuBackButtonMargin(const FMargin& Value)
	{
		SubMenuBackButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuSettingButtonMargin;

	FSocialListStyle& SetSubMenuSettingButtonMargin(const FMargin& Value)
	{
		SubMenuSettingButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin SubMenuListMargin;

	FSocialListStyle& SetSubMenuListMargin(const FMargin& Value)
	{
		SubMenuListMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float SubMenuSeperatorThickness;

	FSocialListStyle& SetSubMenuSeperatorThickness(const float& Value)
	{
		SubMenuSeperatorThickness = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	float PresenceSeperatorThickness;

	FSocialListStyle& SetPresenceSeperatorThickness(const float& Value)
	{
		PresenceSeperatorThickness = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendTipMargin;

	FSocialListStyle& SetFriendTipMargin(const FMargin& Value)
	{
		FriendTipMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendTipPresenceMargin;

	FSocialListStyle& SetFriendTipPresenceMargin(const FMargin& Value)
	{
		FriendTipPresenceMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin FriendTipSeperatorMargin;

	FSocialListStyle& SetFriendTipSeperatorMargin(const FMargin& Value)
	{
		FriendTipSeperatorMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin ToolTipMargin;

	FSocialListStyle& SetToolTipMargin(const FMargin& Value)
	{
		ToolTipMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin TipStatusMargin;

	FSocialListStyle& SetTipStatusMargin(const FMargin& Value)
	{
		TipStatusMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FMargin AddButtonMargin;

	FSocialListStyle& SetAddButtonMargin(const FMargin& Value)
	{
		AddButtonMargin = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FVector2D AddButtonSpacing;

	FSocialListStyle& SetAddButtonSpacing(const FVector2D& Value)
	{
		AddButtonSpacing = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ClanDetailsBrush;

	FSocialListStyle& SetClanDetailsBrush(const FSlateBrush& Value)
	{
		ClanDetailsBrush = Value;
		return *this;
	}

	UPROPERTY(EditAnywhere, Category = Appearance)
	FSlateBrush ClanMembersBrush;

	FSocialListStyle& SetClanMembersBrush(const FSlateBrush& Value)
	{
		ClanMembersBrush = Value;
		return *this;
	}
};
