// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class SAutoTextScroller : public SUserWidget
{
public:
	SLATE_USER_ARGS(SAutoTextScroller) {}
		SLATE_ARGUMENT(const FSocialStyle*, Style)
		SLATE_ATTRIBUTE(FText, Text)
	SLATE_END_ARGS()

	virtual void Construct(const FArguments& InArgs, const TSharedRef<FFriendsFontStyleService>& FontService) = 0;

	virtual void Start() = 0;
	virtual void Stop() = 0;
};
