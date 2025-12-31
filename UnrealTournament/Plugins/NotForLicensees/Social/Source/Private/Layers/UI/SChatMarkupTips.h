// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatMarkupTips : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatMarkupTips) {}
		SLATE_ARGUMENT(const FChatMarkupStyle*, MarkupStyle)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatTipViewModel>& InViewModel, const TSharedRef<FFriendsFontStyleService> InFontService) = 0;
};
