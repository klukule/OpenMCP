#include "OnlineSubsystemMcpPCH.h"
#include "MessageSanitizerMcp.h"

void FMessageSanitizerMcp::SanitizeMessage(const FString& Message, FOnMessageProcessed CompletionDelegate)
{
	CompletionDelegate.ExecuteIfBound(true, Message);
}

void FMessageSanitizerMcp::SanitizeMessageArray(const TArray<FString>& MessageArray, FOnMessageArrayProcessed CompletionDelegate)
{
	CompletionDelegate.ExecuteIfBound(true, MessageArray);
}
