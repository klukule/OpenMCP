#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "McpQueryResult.h"

#define LOCTEXT_NAMESPACE "McpQueryResult"

TSharedPtr<FJsonValue> FMcpQueryResult::Parse(FOnlineError& Output, FHttpResponsePtr HttpResponse)
{
	// When the response is invalid, we assume a connection failure
	if (!HttpResponse.IsValid())
	{
		Output.HttpResult = 0;
		Output.ErrorCode = TEXT("ConnectionFailure");
		Output.ErrorRaw = Output.ErrorCode;
		Output.ErrorMessage = LOCTEXT("ConnectionFailure", "Connection to the server failed.");
		return nullptr;
	}

	Output.HttpResult = HttpResponse->GetResponseCode();
	
	// No content to parse
	if (Output.HttpResult == 204)
	{
		Output.bSucceeded = true;
		Output.ErrorCode = TEXT("");
		Output.ErrorMessage = FText::GetEmpty();
		return nullptr;
	}

	// Handle non-JSON responses
	const FString ContentType = HttpResponse->GetContentType();
	if (!ContentType.StartsWith("application/json"))
	{
		if (Output.HttpResult <= 206)
		{
			Output.bSucceeded = true;
			Output.ErrorCode = TEXT("");
			Output.ErrorMessage = FText::GetEmpty();
		}
		else
		{
			Output.ErrorCode = TEXT("NonJsonErrorResponse");
			Output.ErrorRaw = HttpResponse->GetContentAsString();

			FFormatOrderedArguments Args;
			Args.Add(FText::AsNumber(HttpResponse->GetResponseCode()));
			Args.Add(FText::FromString(HttpResponse->GetURL()));
			Output.ErrorMessage = FText::Format(LOCTEXT("HttpResponse", "HTTP {0} response from {1}"), Args);
		}
		return nullptr;
	}

	// Parse JSON response
	const FString JsonContent = HttpResponse->GetContentAsString();
	Output.ErrorRaw = JsonContent;

	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(MoveTemp(JsonContent));

	TSharedPtr<FJsonValue> Result;
	if (!FJsonSerializer::Deserialize(Reader, Result))
	{
		Output.ErrorCode = TEXT("InvalidJson");
		FFormatOrderedArguments Args;
		Args.Add(FText::FromString(Reader->GetErrorMessage()));
		Output.ErrorMessage = FText::Format(LOCTEXT("InvalidJson", "Unable to parse server response. Bad JSON. Error {0}"), Args);
		return nullptr;
	}

	if (Output.HttpResult <= 206)
	{
		Output.bSucceeded = true;
		Output.ErrorCode = TEXT("");
		Output.ErrorMessage = FText::GetEmpty();
		return Result;
	}

	if (Result->Type != EJson::Object)
	{
		Output.ErrorCode = TEXT("NotObjectJson");
		Output.ErrorMessage = LOCTEXT("NotObjectJson", "Unable to parse server response. Not a JSON object.");
		return Result;
	}

	const TSharedPtr<FJsonObject> JsonObject = Result->AsObject();
	if (!JsonObject->TryGetStringField(TEXT("errorCode"), Output.ErrorCode))
	{
		Output.ErrorCode = TEXT("JsonErrorUnknownCode");
	}

	JsonObject->TryGetNumberField(TEXT("numericErrorCode"), Output.NumericErrorCode);

	// Get error message in English
	FString EnglishError;
	if (!JsonObject->TryGetStringField(TEXT("errorMessage"), EnglishError))
	{
		FFormatOrderedArguments Args;
		Args.Add(FText::FromString(Output.ErrorCode));
		Output.ErrorMessage = FText::Format(LOCTEXT("JsonError", "Server error of type {0}"), Args);
		return Result;
	}

	// Localize error message if necessary
	const FCultureRef CurrentCulture = FInternationalization::Get().GetCurrentCulture();
	if (CurrentCulture->GetTwoLetterISOLanguageName() != TEXT("en"))
	{
		FFormatOrderedArguments Args;
		Args.Add(FText::FromString(Output.ErrorCode));
		Output.ErrorMessage = FText::Format(LOCTEXT("GenericError", "An error occurred while communicating with the game servers ({0})."), Args);
		UE_LOG_ONLINE(Display, TEXT("Non-Localized Error: %s"), *EnglishError);
	}
	else
	{
		Output.ErrorMessage = FText::FromString(EnglishError);
	}
	return Result;
}

TSharedPtr<FJsonValue> FMcpQueryResult::Parse(FHttpResponsePtr HttpResponse)
{
	return Parse(*this, HttpResponse);
}

#undef LOCTEXT_NAMESPACE
