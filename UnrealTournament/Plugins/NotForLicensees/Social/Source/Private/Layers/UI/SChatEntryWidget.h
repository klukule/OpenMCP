// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SChatEntryWidget : public SUserWidget
{
public:
	SLATE_USER_ARGS(SChatEntryWidget) {}

		SLATE_ARGUMENT(const FSocialStyle*, FriendStyle)

		SLATE_ATTRIBUTE(FText, HintText)

	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<class FChatEntryViewModel>& InViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService) = 0;

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
	{
		if (InKeyEvent.GetKey() == EKeys::LeftShift || InKeyEvent.GetKey() == EKeys::RightShift)
		{
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
};
