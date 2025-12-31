// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "FriendsFontStyleService.h"
#include "SChatEntryWidget.h"
#include "RichTextLayoutMarshaller.h"
#include "ChatViewModel.h"
#include "ChatEntryViewModel.h"
#include "ChatEntryCommands.h"
#include "SFriendActions.h"
#include "FriendsFontStyleService.h"

#define LOCTEXT_NAMESPACE ""

class SChatEntryWidgetImpl : public SChatEntryWidget
{
public:
	void Construct(const FArguments& InArgs, const TSharedRef<FChatEntryViewModel>& InViewModel, const TSharedRef<class FFriendsFontStyleService>& InFontService)
	{
		FontService = InFontService;
		FontService->OnUserFontChanged().AddSP(this, &SChatEntryWidgetImpl::FontSettingsChanged);
		ViewModel = InViewModel;
		ViewModel->OnTextValidated().AddSP(this, &SChatEntryWidgetImpl::HandleValidatedText);
		ViewModel->OnChatListSetFocus().AddSP(this, &SChatEntryWidgetImpl::SetFocus);
		ViewModel->OnClearChatEntry().AddSP(this, &SChatEntryWidgetImpl::ClearChatEntry);

		FChatEntryViewModel* ViewModelPtr = ViewModel.Get();
		FriendStyle = *InArgs._FriendStyle;
		HintText = InArgs._HintText;

		Marshaller = FRichTextLayoutMarshaller::Create(
			TArray<TSharedRef<ITextDecorator>>(),
			&FSocialStyleModule::Get()
		);

		OnHyperlinkClicked = FSlateHyperlinkRun::FOnClick::CreateSP(SharedThis(this), &SChatEntryWidgetImpl::HandleNameClicked);

		Marshaller->AppendInlineDecorator(FHyperlinkDecorator::Create(TEXT("UserName"), OnHyperlinkClicked));

		if (PLATFORM_PS4)
		{
			static const FText ConsoleEntryHint = LOCTEXT("ChatEntryHintConsole", "Press X here to chat");
			SetHintText = ConsoleEntryHint;
		}
		else
		{
			static const FText EntryHint = LOCTEXT("ChatEntryHint", "Enter to chat or \"/\" for options");
			SetHintText = HintText.IsSet() ? HintText.Get() : EntryHint;
		}

		SUserWidget::Construct(SUserWidget::FArguments()
		[
			SAssignNew(ChatEntryContainer, SBox)
			.HeightOverride(FriendStyle.ChatStyle.ChatEntryHeight)
			.VAlign(VAlign_Center)
		]);

		CreateChatEntryWidget();
	}

	virtual bool SupportsKeyboardFocus() const override
	{
		return true;
	}

	virtual FReply OnFocusReceived(const FGeometry& MyGeometry, const FFocusEvent& InFocusEvent) override
	{
		if (ViewModel->ShouldCaptureFocus())
		{
			return FReply::Handled().ReleaseMouseCapture();
		}

		return FReply::Handled();
	}

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override
	{
		SUserWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);
		int32 NewWindowWidth = FMath::FloorToInt(AllottedGeometry.GetLocalSize().X);
		if (NewWindowWidth != WindowWidth)
		{
			WindowWidth = NewWindowWidth;
		}
	}

	virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
	{
		return FReply::Handled();
	}

private:
	void FontSettingsChanged()
	{
		CreateChatEntryWidget();
	}

	void CreateChatEntryWidget()
	{
		ChatEntryContainer->SetContent(
			SAssignNew(ChatTextBox, SMultiLineEditableTextBox)
			.IsReadOnly(this, &SChatEntryWidgetImpl::IsReadOnly)
			.ForegroundColor(FriendStyle.ChatStyle.DefaultChatColor)
			.Style(&FriendStyle.ChatStyle.ChatEntryTextStyle)
			.Font(FontService.ToSharedRef(), &FFriendsFontStyleService::GetChatFont)
			.ClearKeyboardFocusOnCommit(false)
			.OnTextCommitted(this, &SChatEntryWidgetImpl::HandleChatEntered)
			.OnKeyDownHandler(this, &SChatEntryWidgetImpl::HandleChatKeydown)
			.HintText(this, &SChatEntryWidgetImpl::GetChatHintTest)
			.OnTextChanged(this, &SChatEntryWidgetImpl::HandleChatTextChanged)
			.ModiferKeyForNewLine(EModifierKey::Shift)
			.Marshaller(Marshaller)
			.WrapTextAt(this, &SChatEntryWidgetImpl::GetChatWrapWidth)
		);
	}

	void HandleChatEntered(const FText& CommittedText, ETextCommit::Type CommitInfo)
	{
		if (CommitInfo == ETextCommit::OnEnter)
		{
			SendChatMessage();
		}
		else if (CommitInfo == ETextCommit::Default)
		{
			ViewModel->ChatLostFocus();
		}
		else if (CommitInfo == ETextCommit::OnCleared)
		{
			if (!ChatTextBox->HasKeyboardFocus())
			{
				ViewModel->ChatLostFocus();
			}
		}
	}

	FReply HandleChatKeydown(const FGeometry& Geometry, const FKeyEvent& KeyEvent)
	{
		return ViewModel->HandleChatKeyEntry(KeyEvent);
	}

	FText GetChatHintTest() const
	{
		return ViewModel->IsChatConnected() ? SetHintText : ViewModel->GetChatDisconnectText();
	}

	void HandleChatTextChanged(const FText& CurrentText)
	{
		FText PlainText = ChatTextBox->GetPlainText();
		FString PlainTextString = PlainText.ToString();

		if (ViewModel->IgnoreNextSpace() && CurrentText.ToString() == TEXT(" "))
		{
			SetText(FText::GetEmpty());
			return;
		}
		else if (ViewModel->IsChatConnected() || PlainTextString.StartsWith(TEXT("/")))
		{
			if (PlainTextString.Len() > ViewModel->GetMaxChatCharacters())
			{
				int32 CharactersOver = PlainTextString.Len() - ViewModel->GetMaxChatCharacters();
				FString CurrentTextString = CurrentText.ToString();
				SetText(FText::FromString(CurrentTextString.LeftChop(CharactersOver - 1)));
				ViewModel->SetErrorText(LOCTEXT("OverCharacterLimitMsg", "Message Over Character Limit"));
			}
			else
			{
				ViewModel->SetErrorText(FText());
			}
		}
		else
		{
			if (!PlainTextString.IsEmpty())
			{
				ViewModel->SetInvalidEntry();
			}
		}

		ViewModel->HandleChatTextChanged(CurrentText, PlainText);
	}

	void HandleValidatedText()
	{
		SetFocus();
		FText InputText = ViewModel->GetValidatedInput();
		SetText(InputText);
		ChatTextBox->GoTo(ETextLocation::EndOfDocument);
	}

	void SendChatMessage()
	{
		const FText& CurrentText = ChatTextBox->GetPlainText();
		if (ViewModel->CheckCharacterLimit(CurrentText))
		{
			ViewModel->SendMessage(ChatTextBox->GetText(), CurrentText);
		}
	}

	void SetFocus()
	{
		if (ChatTextBox.IsValid() && !ChatTextBox->HasKeyboardFocus())
		{
			FWidgetPath WidgetToFocusPath;

			bool bFoundPath = FSlateApplication::Get().FindPathToWidget(ChatTextBox.ToSharedRef(), WidgetToFocusPath);
			if (bFoundPath && WidgetToFocusPath.IsValid())
			{
				FSlateApplication::Get().SetKeyboardFocus(WidgetToFocusPath, EKeyboardFocusCause::SetDirectly);
			}
		}
	}

	void HandleNameClicked(const FSlateHyperlinkRun::FMetadata& Metadata)
	{
		const FString* UsernameString = Metadata.Find(TEXT("Username"));
		const FString* UniqueIDString = Metadata.Find(TEXT("uid"));

		if (UsernameString && UniqueIDString)
		{
			FText Username = FText::FromString(*UsernameString);
			const TSharedRef<FFriendViewModel> FriendViewModel = ViewModel->GetFriendViewModel(*UniqueIDString, Username).ToSharedRef();
			TSharedRef<SWidget> Widget = SNew(SFriendActions, FriendViewModel, FontService.ToSharedRef()).FriendStyle(&FriendStyle);

			FSlateApplication::Get().PushMenu(
				SharedThis(this),
				FWidgetPath(),
				Widget,
				FSlateApplication::Get().GetCursorPos(),
				FPopupTransitionEffect(FPopupTransitionEffect::ContextMenu)
			);
		}
	}

	EVisibility GetLostConnectionVisibility() const
	{
		return ViewModel->IsChatConnected() ? EVisibility::Collapsed : EVisibility::Visible;
	}

	float GetChatWrapWidth() const
	{
		return FMath::Max(WindowWidth - 40.f, 0.0f);
	}

	void ClearChatEntry()
	{
		SetText(FText::GetEmpty());
	}

	void SetText(const FText& InText)
	{
		ChatTextBox->SetText(InText);
	}

	bool IsReadOnly() const
	{
		return ViewModel->IsChatReadOnly();
	}

private:
	TSharedPtr<SBox> ChatEntryContainer;
	FText SetHintText;
	mutable float WindowWidth;
	TSharedPtr<SMultiLineEditableTextBox> ChatTextBox;
	FSocialStyle FriendStyle;
	TSharedPtr<FChatEntryViewModel> ViewModel;
	TAttribute<FText> HintText;
	TSharedPtr<FRichTextLayoutMarshaller> Marshaller;
	FSlateHyperlinkRun::FOnClick OnHyperlinkClicked;

	TSharedPtr<FFriendsFontStyleService> FontService;
};

TSharedRef<SChatEntryWidget> SChatEntryWidget::New()
{
	return MakeShareable(new SChatEntryWidgetImpl());
}

#undef LOCTEXT_NAMESPACE
