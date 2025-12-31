// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "BaseTextLayoutMarshaller.h"
#include "ChatTextLayoutMarshaller.h"
#include "ChatItemViewModel.h"
#include "TimeStampRun.h"
#include "ChatDisplayService.h"
#include "FriendsFontStyleService.h"
#include "RichTextMarkupProcessing.h"

class FSocialChatLine
	: public TSharedFromThis<FSocialChatLine>
{
public:
	FSocialChatLine(TSharedRef<SWidget> InOwningWidget)
		: OwningWidget(InOwningWidget)
	{
		FadeCurveSequence = FCurveSequence();
		FadeCurve = FadeCurveSequence.AddCurve(0, 0.5f);
	}

	void FadeIn()
	{
		if (FadeCurveSequence.IsInReverse())
		{
			FadeCurveSequence.Play(OwningWidget);
		}
	}

	void FadeOut()
	{
		if (!FadeCurveSequence.IsInReverse())
		{
			FadeCurveSequence.PlayReverse(OwningWidget);
		}
	}

	float GetTransparency()
	{
		return FadeCurveSequence.GetLerp();
	}

	void ForceFaded()
	{
		FadeCurveSequence.JumpToEnd();
	}

	TSharedRef<SWidget> OwningWidget;
	FCurveSequence FadeCurveSequence;
	FCurveHandle FadeCurve;
};


class FChatItemTransparency
	: public IChatItemTransparency
	, public TSharedFromThis<FChatItemTransparency>
{
public:
	~FChatItemTransparency()
	{
		ChatLines.Empty();
	}

	FChatItemTransparency(TSharedRef<SWidget> InOwningWidget)
		: OwningWidget(InOwningWidget)
		, bCacheViewed(false) {}

	virtual float GetTransparency(int32 LineIndex, bool bShouldFade) override
	{
		while (ChatLines.Num() <= LineIndex)
		{
			TSharedPtr<FSocialChatLine> LineModel = MakeShareable(new FSocialChatLine(OwningWidget));
			ChatLines.Add(LineModel.ToSharedRef());
			if (bCacheViewed)
			{
				LineModel->ForceFaded();
			}
		}
		if (bShouldFade)
		{
			ChatLines[LineIndex]->FadeOut();
		}
		else
		{
			ChatLines[LineIndex]->FadeIn();
		}

		return ChatLines[LineIndex]->GetTransparency();
	}

	void SetForceFade(bool bForceFade)
	{
		bCacheViewed = bForceFade;
	}

private:
	TArray<TSharedRef<FSocialChatLine>> ChatLines;
	TSharedRef<SWidget> OwningWidget;
	bool bCacheViewed;
};

class FNoChromeChatTransparency
	: public IChatItemTransparency
	, public TSharedFromThis<FNoChromeChatTransparency>
{
public:
	FNoChromeChatTransparency(const TSharedPtr<FChatItemViewModel>& NewMessage, float InStaleTime, float InExpireTime)
		: ChatItem(NewMessage)
		, StaleTime(InStaleTime)
		, ExpireTime(InExpireTime)
		, StaleOpacity(0.6f)
		, ChatTransparency(1.f) {}

	~FNoChromeChatTransparency()
	{
		ClearTicker();
	}

	void FadeIn()
	{
		ChatItem->SetViewed();
		if (!ChatItem->IsExpired())
		{
			StartTicker();
		}
	}

	void FadeOut(bool AutoFade)
	{
		ChatTransparency = 0;
	}

	virtual float GetTransparency(int32 LineIndex, bool bShouldFade) override
	{
		if (!bShouldFade)
		{
			if (ChatItem->IsStale() || ChatItem->IsExpired())
			{
				return StaleOpacity;
			}
		}
		else
		{
			if (ChatItem->IsExpired())
			{
				return 0.0f;
			}
			else if (ChatItem->IsStale())
			{
				return StaleOpacity;
			}
		}

		return ChatTransparency;
	}

private:
	bool HandleTicker(float Delay)
	{
		if (ChatItem->IsStale())
		{
			ChatItem->SetExpired();
			ClearTicker();
		}
		else
		{
			ChatItem->SetStale();
			StartTicker();
		}
		return false;
	}

	void StartTicker()
	{
		ClearTicker();
		TickerHandle = FTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSP(this, &FNoChromeChatTransparency::HandleTicker), ChatItem->IsStale() ? ExpireTime : StaleTime);
	}

	void ClearTicker()
	{
		if (TickerHandle.IsValid())
		{
			FTicker::GetCoreTicker().RemoveTicker(TickerHandle);
			TickerHandle.Reset();
		}
	}

private:
	TSharedPtr<FChatItemViewModel> ChatItem;
	float StaleTime;
	float ExpireTime;
	float StaleOpacity;

	FDelegateHandle TickerHandle;

	float ChatTransparency;
};

class FChatTextLayoutMarshallerImpl
	: public FChatTextLayoutMarshaller
	, public TSharedFromThis<FChatTextLayoutMarshallerImpl>
{
public:
	virtual ~FChatTextLayoutMarshallerImpl() {};

	virtual void SetText(const FString& SourceString, FTextLayout& TargetTextLayout) override
	{
		TextLayout = &TargetTextLayout;

		for (const auto& Message : Messages)
		{
			FormatMessage(Message, false);
		}
	}

	virtual void GetText(FString& TargetString, const FTextLayout& SourceTextLayout) override
	{
		SourceTextLayout.GetAsText(TargetString);
	}

	virtual void AddUserNameHyperlinkDecorator(const TSharedRef<FHyperlinkDecorator>& InNameHyperlinkDecorator) override
	{
		NameHyperlinkDecorator = InNameHyperlinkDecorator;
	}

	virtual bool AppendMessage(const TSharedPtr<FChatItemViewModel>& NewMessage, bool GroupText) override
	{
		Messages.Add(NewMessage);
		return FormatMessage(NewMessage, GroupText);
	}

	bool FormatMessage(const TSharedPtr<FChatItemViewModel>& NewMessage, bool GroupText)
	{
		FTextBlockStyle HighlightedTextStyle = DecoratorStyleSet->ChatStyle.TextStyle;
		HighlightedTextStyle.Font = FontService->GetChatFont();
		HighlightedTextStyle.ColorAndOpacity = GetChatColor(NewMessage->GetMessageType());

		FTextBlockStyle TimeStampTextStyle = DecoratorStyleSet->ChatStyle.TimeStampTextStyle;
		FLinearColor TimeStampColor = DecoratorStyleSet->ChatStyle.TimeStampColor;
		TimeStampTextStyle.ColorAndOpacity = TimeStampColor;
		TimeStampTextStyle.Font = FontService->GetSmallFont();

		FTextBlockStyle MessageTextStyle = DecoratorStyleSet->ChatStyle.TextStyle;
		MessageTextStyle.Font = FontService->GetChatFont();
		if (NewMessage->GetMessageType() == EChatMessageType::Team)
		{
			MessageTextStyle.ColorAndOpacity = DecoratorStyleSet->ChatStyle.DefaultChatColor;
		}
		else
		{
			MessageTextStyle.ColorAndOpacity = GetChatColor(NewMessage->GetMessageType());
		}

		TSharedRef<FTextLayout> TextLayoutRef = TextLayout->AsShared();

		FTextRange ModelRange;
		TSharedRef<FString> ModelString = MakeShareable(new FString());
		TArray<TSharedRef<IRun>> Runs;

		if (!GroupText)
		{
			if (bShowTimeStamp)
			{
				TSharedRef<FSlateFontMeasure> FontMeasure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
				int16 Baseline = FontMeasure->GetBaseline(TimeStampTextStyle.Font);
				FTimeStampRun::FTimeStampRunInfo WidgetRunInfo = FTimeStampRun::FTimeStampRunInfo(NewMessage->GetMessageTime(), Baseline, TimeStampTextStyle, TimestampMeasure);
				ModelRange.BeginIndex = ModelString->Len();
				TSharedPtr<ISlateRun> Run = FTimeStampRun::Create(TextLayoutRef, FRunInfo(), ModelString, WidgetRunInfo, true);
				*ModelString += (" ");
				ModelRange.EndIndex = ModelString->Len();
				Runs.Add(Run.ToSharedRef());

				static const FText SpaceText = NSLOCTEXT("SChatWindow", "Space", " ");
				ModelRange.BeginIndex = ModelString->Len();
				*ModelString += SpaceText.ToString();
				ModelRange.EndIndex = ModelString->Len();
				Runs.Add(FSlateTextRun::Create(FRunInfo(), ModelString, HighlightedTextStyle, ModelRange));
			}

			if (IsMultiChat && NewMessage->GetMessageType() == EChatMessageType::Whisper && NewMessage->IsFromSelf())
			{
				static const FText ToText = NSLOCTEXT("SChatWindow", "ChatTo", "to ");
				ModelRange.BeginIndex = ModelString->Len();
				*ModelString += ToText.ToString();
				ModelRange.EndIndex = ModelString->Len();
				Runs.Add(FSlateTextRun::Create(FRunInfo(), ModelString, HighlightedTextStyle, ModelRange));
			}

			if (NewMessage->GetMessageType() == EChatMessageType::Game || NewMessage->GetMessageType() == EChatMessageType::Admin || NewMessage->GetMessageType() == EChatMessageType::GameAdmin)
			{
				// Empty
			}
			else if (NameHyperlinkDecorator.IsValid() && (!NewMessage->IsFromSelf() || (IsMultiChat && NewMessage->GetMessageType() == EChatMessageType::Whisper)))
			{
				FString MessageText = GetSenderName(NewMessage);
				if (!NewMessage->GetCharacterName().IsEmpty())
				{
					MessageText += TEXT(" <") + NewMessage->GetCharacterName() + TEXT(">");
				}

				MessageText += TEXT(": ");

				int32 NameLen = MessageText.Len();

				FString UIDMetaData = GetUserID(NewMessage);
				FString UsernameMetaData = GetSenderName(NewMessage);
				FString StyleMetaData = FontService->GetHyperlinkStyle(NewMessage->GetMessageType());

				MessageText += UIDMetaData;
				MessageText += UsernameMetaData;
				MessageText += StyleMetaData;

				FTextRunParseResults ParseInfo = FTextRunParseResults("a", FTextRange(0, MessageText.Len()), FTextRange(0, NameLen));

				int32 StartPos = NameLen;
				int32 EndPos = NameLen + UIDMetaData.Len();
				ParseInfo.MetaData.Add(TEXT("uid"), FTextRange(StartPos, EndPos));
				StartPos = EndPos;
				EndPos += UsernameMetaData.Len();
				ParseInfo.MetaData.Add(TEXT("UserName"), FTextRange(StartPos, EndPos));
				StartPos = EndPos;
				EndPos += StyleMetaData.Len();
				ParseInfo.MetaData.Add(TEXT("Style"), FTextRange(StartPos, EndPos));

				TSharedPtr<ISlateRun> Run = NameHyperlinkDecorator->Create(TextLayoutRef, ParseInfo, MessageText, ModelString, &FSocialStyleModule::Get());
				Runs.Add(Run.ToSharedRef());
			}
			else
			{
				ModelRange.BeginIndex = ModelString->Len();
				*ModelString += NewMessage->GetSenderName().ToString();

				if (!NewMessage->GetCharacterName().IsEmpty())
				{
					*ModelString += " <" + NewMessage->GetCharacterName() + ">";
				}
				*ModelString += TEXT(": ");

				ModelRange.EndIndex = ModelString->Len();
				Runs.Add(FSlateTextRun::Create(FRunInfo(), ModelString, HighlightedTextStyle, ModelRange));
			}
		}

		FString MessageString = NewMessage->GetMessage().ToString();
		TArray<FTextLayout::FNewLineData> LinesToAdd;
		TArray<FString> MessageLines;
		MessageString.ParseIntoArrayLines(MessageLines);
		LinesToAdd.Reserve(MessageLines.Num());

		int32 LineModelNum = TextLayout->GetLineModels().Num();

		for (int32 Range = 0; Range < MessageLines.Num(); Range++)
		{
			if (CustomDecorators.Num() == 0 || !NewMessage->IsCustomDecoratorsAllowed())
			{
				ProcessMessage(Range == 0, LinesToAdd, MessageLines[Range], ModelString, Runs, MessageTextStyle);
			}
			else
			{
				ParseMessage(Range == 0, LinesToAdd, MessageLines[Range], ModelString, Runs, MessageTextStyle);
			}
		}
		TextLayout->AddLines(LinesToAdd);

		if (ChatDisplayService->HideChatChrome())
		{
			TSharedPtr<FNoChromeChatTransparency> ChatFadeItemPtr = MakeShareable(new FNoChromeChatTransparency(NewMessage, ChatDisplayService->GetMessageStaleTime(), ChatDisplayService->GetMessageExpireTime()));
			for (int32 Index = LineModelNum; Index < TextLayout->GetLineModels().Num(); Index++)
			{
				ItemTransparencyMap.Add(Index, ChatFadeItemPtr.ToSharedRef());
			}
			ChatFadeItemPtr->FadeIn();
		}
		else
		{
			for (int32 Index = LineModelNum; Index < TextLayout->GetLineModels().Num(); Index++)
			{
				TSharedPtr<FChatItemTransparency> ChatFadeItemPtr = MakeShareable(new FChatItemTransparency(OwningWidget.ToSharedRef()));
				ItemTransparencyMap.Add(Index, ChatFadeItemPtr.ToSharedRef());
				if (DefaultChannel != ChatDisplayService->GetActiveTabChannel())
				{
					ChatFadeItemPtr->SetForceFade(true);
				}
			}
		}

		return true;
	}

	void ProcessMessage(bool bFirstLine, TArray<FTextLayout::FNewLineData>& LinesToAdd, const FString& MessageLine, const TSharedRef<FString>& ModelString, TArray<TSharedRef<IRun>>& Runs, const FTextBlockStyle& MessageTextStyle)
	{
		TSharedRef<FString> ProcessedString = MakeShareable(new FString(MessageLine));
		FTextRange StringRange = FTextRange(0, ProcessedString->Len());

		if (bFirstLine)
		{
			AppendRunsForText(FTextRunParseResults(FString(), StringRange), *ProcessedString, ModelString, Runs, MessageTextStyle);
			LinesToAdd.Emplace(MoveTemp(ModelString), MoveTemp(Runs));
		}
		else
		{
			TSharedRef<FString> LineString = MakeShareable(new FString());
			TArray<TSharedRef<IRun>> LineRuns;
			AppendRunsForText(FTextRunParseResults(FString(), StringRange), *ProcessedString, LineString, LineRuns, MessageTextStyle);
			LinesToAdd.Emplace(MoveTemp(LineString), MoveTemp(LineRuns));
		}
	}

	void ParseMessage(bool bFirstLine, TArray<FTextLayout::FNewLineData>& LinesToAdd, const FString& MessageLine, const TSharedRef<FString>& ModelString, TArray<TSharedRef<IRun>>& Runs, const FTextBlockStyle& MessageTextStyle)
	{
		TArray<FTextLineParseResults> LineParseResultsArray;
		FString ProcessedString;
		Parser->Process(LineParseResultsArray, MessageLine, ProcessedString);

		for (const FTextLineParseResults& LineParseResults : LineParseResultsArray)
		{
			TSharedRef<FString> LineString = MakeShareable(new FString());
			TArray<TSharedRef<IRun>> LineRuns;

			for (const FTextRunParseResults& RunParseResult : LineParseResults.Runs)
			{
				if (bFirstLine)
				{
					AppendRunsForText(RunParseResult, ProcessedString, ModelString, Runs, MessageTextStyle);
				}
				else
				{
					AppendRunsForText(RunParseResult, ProcessedString, LineString, LineRuns, MessageTextStyle);
				}
			}

			if (bFirstLine)
			{
				LinesToAdd.Emplace(MoveTemp(ModelString), MoveTemp(Runs));
			}
			else
			{
				LinesToAdd.Emplace(MoveTemp(LineString), MoveTemp(LineRuns));
			}
		}
	}

	void AppendRunsForText(const FTextRunParseResults& TextRun,
	                       const FString& ProcessedString,
	                       const TSharedRef<FString>& InOutModelText,
	                       TArray<TSharedRef<IRun>>& Runs,
	                       const FTextBlockStyle& MessageTextStyle)
	{
		TSharedPtr<ISlateRun> Run;

		const FSocialDecoratorData* DecoratorData = TryGetDecorator(ProcessedString, TextRun);
		const ISlateStyle* CustomStyleSet = DecoratorData && DecoratorData->DecoratorStyle ? DecoratorData->DecoratorStyle : &FSocialStyleModule::Get();

		if (DecoratorData)
		{
			Run = DecoratorData->Decorator->Create(TextLayout->AsShared(), TextRun, ProcessedString, InOutModelText, CustomStyleSet);
		}
		else
		{
			FRunInfo RunInfo(TextRun.Name);
			for (const TPair<FString, FTextRange>& Pair : TextRun.MetaData)
			{
				RunInfo.MetaData.Add(Pair.Key, ProcessedString.Mid(Pair.Value.BeginIndex, Pair.Value.EndIndex - Pair.Value.BeginIndex));
			}

			const FTextBlockStyle* TextBlockStyle;
			FTextRange ModelRange;
			ModelRange.BeginIndex = InOutModelText->Len();
			if (!(TextRun.Name.IsEmpty()) && CustomStyleSet->HasWidgetStyle<FTextBlockStyle>(FName(*TextRun.Name)))
			{
				*InOutModelText += ProcessedString.Mid(TextRun.ContentRange.BeginIndex, TextRun.ContentRange.EndIndex - TextRun.ContentRange.BeginIndex);
				TextBlockStyle = &(CustomStyleSet->GetWidgetStyle<FTextBlockStyle>(FName(*TextRun.Name)));
			}
			else
			{
				*InOutModelText += ProcessedString.Mid(TextRun.OriginalRange.BeginIndex, TextRun.OriginalRange.EndIndex - TextRun.OriginalRange.BeginIndex);
				TextBlockStyle = &MessageTextStyle;
			}
			ModelRange.EndIndex = InOutModelText->Len();

			Run = FSlateTextRun::Create(RunInfo, InOutModelText, *TextBlockStyle, ModelRange);
		}
		Runs.Add(Run.ToSharedRef());
	}

	virtual bool AppendLineBreak() override
	{
		return true;
	}

	virtual void SetOwningWidget(TSharedRef<SWidget> InOwningWidget) override
	{
		OwningWidget = InOwningWidget;
	}

	virtual void ClearOwningWidget() override
	{
		OwningWidget.Reset();
	}

	virtual void SetTimeStampMeasure(FVector2D NewMeasure) override
	{
		TimestampMeasure = NewMeasure;
	}

	virtual void SetShowTimeStamp(bool bInShowTimestamp) override
	{
		bShowTimeStamp = bInShowTimestamp;
	}

	virtual void ClearLines() override
	{
		if (FSlateApplication::IsInitialized())
		{
			TextLayout->ClearLines();
			TSharedRef<FString> LineText = MakeShareable(new FString());

			TArray<TSharedRef<IRun>> Runs;
			Runs.Add(FSlateTextRun::Create(FRunInfo(), LineText, DecoratorStyleSet->ChatStyle.TextStyle));
			TextLayout->AddLine(FTextLayout::FNewLineData(MoveTemp(LineText), MoveTemp(Runs)));
		}
	}

	virtual float GetLineOpacity(int32 LineModelIndex, int32 LineViewIndex, int32 LineCount) override
	{
		TSharedRef<IChatItemTransparency>* ItemTransparency = ItemTransparencyMap.Find(LineModelIndex);

		if (ItemTransparency != nullptr)
		{
			if (ChatDisplayService->HideChatChrome())
			{
				return ItemTransparency->Get().GetTransparency(0, ChatDisplayService->GetEntryBarVisibility() != EVisibility::Visible);
			}
			else
			{
				int32 LineNumbers = TextLayout->GetLineViews().Num();
				int32 FadeIndex = LineNumbers - ChatDisplayService->GetMinimizedChatMessageNum() - 1;
				bool bShouldFade = LineCount < FadeIndex && ChatDisplayService->IsChatMinimized();
				return ItemTransparency->Get().GetTransparency(LineViewIndex, bShouldFade);
			}
		}
		return 1.0;
	}

	virtual void AddCustomDecorator(const FSocialDecoratorData& InDecorator) override
	{
		CustomDecorators.Add(InDecorator);
	}

protected:
	FChatTextLayoutMarshallerImpl(const FSocialStyle* const InDecoratorStyleSet,
	                              const TSharedPtr<FFriendsFontStyleService>& InFontService,
	                              bool InIsMultiChat, bool bInShowTimeStamp,
	                              FVector2D InTimestampMeasure,
	                              const TSharedRef<FChatDisplayService>& InChatDisplayService,
	                              EChatMessageType::Type InDefaultChanel)
		: DecoratorStyleSet(InDecoratorStyleSet)
		, FontService(InFontService)
		, TextLayout(nullptr)
		, IsMultiChat(InIsMultiChat)
		, bShowTimeStamp(bInShowTimeStamp)
		, TimestampMeasure(InTimestampMeasure)
		, ChatDisplayService(InChatDisplayService)
		, DefaultChannel(InDefaultChanel)
		, LastDisplayedMessageTime(FDateTime::UtcNow())
		, VisibilityOverride(true)
		, Parser(FDefaultRichTextMarkupParser::Create()) {}

	const FSocialDecoratorData* TryGetDecorator(const FString& Line, const FTextRunParseResults& TextRun) const
	{
		for (int DecoratorIndex = 0; DecoratorIndex < CustomDecorators.Num(); DecoratorIndex++)
		{
			if (CustomDecorators[DecoratorIndex].Decorator->Supports(TextRun, Line))
			{
				return &CustomDecorators[DecoratorIndex];
			}
		}
		return nullptr;
	}

	const FLinearColor GetChatColor(EChatMessageType::Type MessageType)
	{
		FLinearColor TextColor;
		switch (MessageType)
		{
		case EChatMessageType::Global:
			return DecoratorStyleSet->ChatStyle.GlobalChatColor;
		case EChatMessageType::Whisper:
			return DecoratorStyleSet->ChatStyle.WhisperChatColor;
		case EChatMessageType::Party:
			return DecoratorStyleSet->ChatStyle.PartyChatColor;
		case EChatMessageType::Game:
			return DecoratorStyleSet->ChatStyle.GameChatColor;
		case EChatMessageType::Team:
			return DecoratorStyleSet->ChatStyle.TeamChatColor;
		case EChatMessageType::Admin:
			return DecoratorStyleSet->ChatStyle.AdminChatColor;
		case EChatMessageType::GameAdmin:
			return DecoratorStyleSet->ChatStyle.GameAdminChatColor;
		}
		return DecoratorStyleSet->ChatStyle.DefaultChatColor;
	}

	FString GetSenderName(TSharedPtr<FChatItemViewModel> ChatItem)
	{
		if (ChatItem->IsFromSelf())
		{
			return ChatItem->GetRecipientName().ToString();
		}
		else
		{
			return ChatItem->GetSenderName().ToString();
		}
	}

	FString GetUserID(TSharedPtr<FChatItemViewModel> ChatItem)
	{
		if (ChatItem->IsFromSelf())
		{
			if (ChatItem->GetRecipientID().IsValid())
			{
				return ChatItem->GetRecipientID()->ToString();
			}
		}
		else
		{
			if (ChatItem->GetSenderID().IsValid())
			{
				return ChatItem->GetSenderID()->ToString();
			}
		}
		return FString();
	}

private:
	const FSocialStyle* DecoratorStyleSet;
	TSharedPtr<FFriendsFontStyleService> FontService;

	TArray<TSharedPtr<FChatItemViewModel>> Messages;

	TSharedPtr<FHyperlinkDecorator> NameHyperlinkDecorator;
	FTextLayout* TextLayout;
	bool IsMultiChat;
	bool bShowTimeStamp;
	FVector2D TimestampMeasure;
	TSharedRef<FChatDisplayService> ChatDisplayService;
	EChatMessageType::Type DefaultChannel;
	FDateTime LastDisplayedMessageTime;
	TMap<int32, TSharedRef<IChatItemTransparency>> ItemTransparencyMap;
	TSharedPtr<SWidget> OwningWidget;
	bool VisibilityOverride;
	TSharedPtr<FDefaultRichTextMarkupParser> Parser;
	TArray<FSocialDecoratorData> CustomDecorators;

	friend FChatTextLayoutMarshallerFactory;
};

TSharedRef<FChatTextLayoutMarshaller> FChatTextLayoutMarshallerFactory::Create(const FSocialStyle* const InDecoratorStyleSet, const TSharedPtr<FFriendsFontStyleService>& FontService, bool InIsMultiChat, bool bInShowTimeStamp, FVector2D InTimestampMeasure, const TSharedRef<FChatDisplayService>& ChatDisplayService, EChatMessageType::Type InDefaultChanel)
{
	TSharedRef<FChatTextLayoutMarshallerImpl> ChatMarshaller = MakeShareable(new FChatTextLayoutMarshallerImpl(InDecoratorStyleSet, FontService, InIsMultiChat, bInShowTimeStamp, InTimestampMeasure, ChatDisplayService, InDefaultChanel));
	return ChatMarshaller;
}
