// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

class FChatTextLayout : public FSlateTextLayout
{
public:
	static TSharedRef<FChatTextLayout> Create(FTextBlockStyle InDefaultTextStyle, const TSharedRef<SWidget>& InOwningWidget, TSharedRef<class FChatDisplayService>& InChatDisplayService, const TSharedRef<class FChatTextLayoutMarshaller>& InMarshaller)
	{
		TSharedRef<FChatTextLayout> Layout = MakeShareable(new FChatTextLayout(MoveTemp(InDefaultTextStyle), InOwningWidget, InChatDisplayService, InMarshaller));
		Layout->AggregateChildren();

		return Layout;
	}

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyClippingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

protected:
	FChatTextLayout(FTextBlockStyle InDefaultTextStyle, const TSharedRef<SWidget>& InOwningWidget, TSharedRef<class FChatDisplayService>& InChatDisplayService, const TSharedRef<class FChatTextLayoutMarshaller>& InMarshaller)
		: FSlateTextLayout(MoveTemp(InDefaultTextStyle))
		, OwningWidget(InOwningWidget)
		, ChatDisplayService(InChatDisplayService)
		, Marshaller(InMarshaller) {}

private:
	TSharedRef<SWidget> OwningWidget;
	TSharedRef<class FChatDisplayService> ChatDisplayService;
	TSharedRef<class FChatTextLayoutMarshaller> Marshaller;
};
