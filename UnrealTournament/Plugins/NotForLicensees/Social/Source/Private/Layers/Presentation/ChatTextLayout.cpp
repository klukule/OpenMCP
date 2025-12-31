// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "ChatItemViewModel.h"
#include "ChatDisplayService.h"
#include "ChatTextLayout.h"
#include "ChatTextLayoutMarshaller.h"

int32 FChatTextLayout::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyClippingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSlateRect ClippingRect = AllottedGeometry.GetClippingRect().IntersectionWith(MyClippingRect);

	int32 HighestLayerId = LayerId;
	int32 LastLineIndex = LineViews.Num();
	int32 FirstIndex = FMath::Max(0, LastLineIndex - ChatDisplayService->GetMinimizedChatMessageNum());
	int32 CurrentLineIndex = INDEX_NONE;
	int32 ModelIndex = INDEX_NONE;
	int32 LineCount = INDEX_NONE;

	FSlateFontInfo MyFont(FPaths::EngineContentDir() / TEXT("Slate/Fonts/Roboto-Regular.ttf"), 10);

	for (const FTextLayout::FLineView& LineView : LineViews)
	{
		if (ModelIndex != LineView.ModelIndex)
		{
			ModelIndex = LineView.ModelIndex;
			CurrentLineIndex = INDEX_NONE;
		}

		CurrentLineIndex++;
		LineCount++;

		const FSlateRect LineViewRect(AllottedGeometry.AbsolutePosition + LineView.Offset, AllottedGeometry.AbsolutePosition + LineView.Offset + LineView.Size);
		const FSlateRect VisibleLineView = ClippingRect.IntersectionWith(LineViewRect);
		if (VisibleLineView.IsEmpty())
		{
			continue;
		}

		const int32 HighestUnderlayLayerId = OnPaintHighlights(Args, LineView, LineView.UnderlayHighlights, DefaultTextStyle, AllottedGeometry, ClippingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);

		const int32 BlockDebugLayer = HighestUnderlayLayerId;
		const int32 TextLayer = BlockDebugLayer + 1;
		int32 HighestBlockLayerId = TextLayer;

		FWidgetStyle BlendedWidgetStyle = InWidgetStyle;

		BlendedWidgetStyle.BlendColorAndOpacityTint(FLinearColor(1, 1, 1, Marshaller->GetLineOpacity(LineView.ModelIndex, CurrentLineIndex, LineCount)));

		for (const TSharedRef<ILayoutBlock>& Block : LineView.Blocks)
		{
			const TSharedRef<ISlateRun> Run = StaticCastSharedRef<ISlateRun>(Block->GetRun());

			int32 HighestRunLayerId = TextLayer;
			const TSharedPtr<ISlateRunRenderer> RunRenderer = StaticCastSharedPtr<ISlateRunRenderer>(Block->GetRenderer());
			if (RunRenderer.IsValid())
			{
				HighestRunLayerId = RunRenderer->OnPaint(Args, LineView, Run, Block, DefaultTextStyle, AllottedGeometry, ClippingRect, OutDrawElements, TextLayer, BlendedWidgetStyle, bParentEnabled);
			}
			else
			{
				HighestRunLayerId = Run->OnPaint(Args, LineView, Block, DefaultTextStyle, AllottedGeometry, ClippingRect, OutDrawElements, TextLayer, BlendedWidgetStyle, bParentEnabled);
			}

			HighestBlockLayerId = FMath::Max(HighestBlockLayerId, HighestRunLayerId);
		}

		const int32 HighestOverlayLayerId = OnPaintHighlights(Args, LineView, LineView.OverlayHighlights, DefaultTextStyle, AllottedGeometry, ClippingRect, OutDrawElements, HighestBlockLayerId, BlendedWidgetStyle, bParentEnabled);
		HighestLayerId = FMath::Max(HighestLayerId, HighestOverlayLayerId);
	}

	return HighestLayerId;
}
