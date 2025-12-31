// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FChatTipViewModel
	: public TSharedFromThis<FChatTipViewModel>
{
public:
	virtual ~FChatTipViewModel() {}

	virtual TArray<TSharedRef<class IChatTip>>& GetChatTips() = 0;

	virtual TSharedPtr<class IChatTip> GetActiveTip() = 0;

	DECLARE_EVENT(FChatTipViewModel, FChatTipAvailable)

	virtual FChatTipAvailable& OnChatTipAvailable() = 0;

	DECLARE_EVENT_OneParam(FChatTipViewModel, FChatTipSelected, TSharedRef<class IChatTip> /* Selected Tip */)

	virtual FChatTipSelected& OnChatTipSelected() = 0;
};

FACTORY(TSharedRef< FChatTipViewModel >, FChatTipViewModel, const TSharedRef<class FFriendsChatMarkupService>& MarkupService);
