#pragma once

#include "IMessageSanitizerInterface.h"

/**
 * Message sanitizer implementation for MCP
 */
class FMessageSanitizerMcp : public IMessageSanitizer
{
public:
	//~ Begin IMessageSanitizer interface
	virtual void SanitizeMessage(const FString& Message, FOnMessageProcessed CompletionDelegate) override;
	virtual void SanitizeMessageArray(const TArray<FString>& MessageArray, FOnMessageArrayProcessed CompletionDelegate) override;
	//~ End IMessageSanitizer interface
};
