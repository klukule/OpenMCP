// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#pragma once

#include "BaseTextLayoutMarshaller.h"

class IChatItemTransparency
{
public:
	virtual ~IChatItemTransparency() {};
	virtual float GetTransparency(int32 LineIndex, bool bShouldFade) = 0;
};

struct FSocialDecoratorData
{
	TSharedRef<ITextDecorator> Decorator;
	const ISlateStyle* DecoratorStyle;

	FSocialDecoratorData(TSharedRef<ITextDecorator> InDecorator, const ISlateStyle* InDecoratorStyle)
		: Decorator(InDecorator)
		, DecoratorStyle(InDecoratorStyle) {}
};


class FChatTextLayoutMarshaller
	: public FBaseTextLayoutMarshaller
{
public:
	virtual ~FChatTextLayoutMarshaller() {}

	virtual void AddUserNameHyperlinkDecorator(const TSharedRef<class FHyperlinkDecorator>& InNameHyperlinkDecorator) = 0;
	virtual bool AppendMessage(const TSharedPtr<class FChatItemViewModel>& NewMessage, bool GroupText) = 0;
	virtual bool AppendLineBreak() = 0;
	virtual void SetOwningWidget(TSharedRef<SWidget> InOwningWidget) = 0;
	virtual void ClearOwningWidget() = 0;
	virtual void SetTimeStampMeasure(FVector2D NewMeasure) = 0;
	virtual void SetShowTimeStamp(bool bInShowTimestamp) = 0;
	virtual void ClearLines() = 0;
	virtual float GetLineOpacity(int32 LineModelIndex, int32 LineViewIndex, int32 LineCount) = 0;
	virtual void AddCustomDecorator(const struct FSocialDecoratorData& InDecorator) = 0;
};

FACTORY(TSharedRef< FChatTextLayoutMarshaller >, FChatTextLayoutMarshaller,
        const FSocialStyle* const InDecoratorStyleSet,
        const TSharedPtr<FFriendsFontStyleService>& FontService,
        bool InIsMultiChat,
        bool bInShowTimeStamp,
        FVector2D TimeStampMeasure,
        const TSharedRef<class FChatDisplayService>& ChatDisplayService,
        EChatMessageType::Type DefaultChanel);
