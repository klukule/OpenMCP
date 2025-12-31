// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "SocialPrivatePCH.h"
#include "MessageSanitizerService.h"

struct FSanitizeMessageStruct
{
	FSanitizeMessageStruct(TSharedRef<FFriendChatMessage> InMessage, FOnMessageProcessedEvent InProcessCompleteDelegate)
		: MessageContainer(InMessage)
		, CompletionDelegate(InProcessCompleteDelegate) {}

	TSharedRef<FFriendChatMessage> MessageContainer;
	FOnMessageProcessedEvent CompletionDelegate;
};

struct FProfanityNode
{
	TArray<FProfanityNode> ChildNodes;
	const TCHAR Character;
	bool bIsEndNode;

	FProfanityNode(const TCHAR& InCharacter)
		: Character(InCharacter)
		, bIsEndNode(false) {}
};

class FMessageSanitizerServiceImpl
	: public FMessageSanitizerService
	, public FTickerObjectBase
{
public:
	~FMessageSanitizerServiceImpl() {}

	virtual void InitializeBlackList(TArray<FString>& WordList) override
	{
		PendingBlackList += WordList;
		bUpdateNeeded = true;
	}

	virtual void InitializeWhiteList(TArray<FString>& WordList) override
	{
		PendingWhiteList += WordList;
		bUpdateNeeded = true;
	}

	virtual void SetWholeWordProfanityOnly(bool bInWholeWords) override
	{
		bMatchWholeWords = bInWholeWords;
	}

	virtual void SetChatProfanityCheckInterval(float InTime) override
	{
		ProfanityCheckInterval = InTime;
	}

	virtual void SetProfanityCharacter(TCHAR& InCharacter) override
	{
		PendingProfanityCharacter = InCharacter;
		bUpdateNeeded = true;
	}

	virtual void AddMessage(TSharedRef<FFriendChatMessage> Message) override
	{
		MessageQueue.Add(Message);
	}

	DECLARE_DERIVED_EVENT(FMessageSanitizerService, FMessageSanitizerService::FMessageSanitizedEvent, FMessageSanitizedEvent)

	virtual FMessageSanitizedEvent& OnMessageSanitized() override
	{
		return MessageSanitizedDelegate;
	}

	virtual bool Tick(float DeltaTime) override
	{
		TimeSinceLastMessage = FMath::Min(ProfanityCheckInterval, TimeSinceLastMessage + DeltaTime);

		if (!bIsProcessing && TimeSinceLastMessage == ProfanityCheckInterval && MessageQueue.Num() > 0)
		{
			ProcessNextMessage();
			TimeSinceLastMessage = 0.f;
		}
		else if (!bIsProcessing && bUpdateNeeded)
		{
			if (PendingWhiteList.Num())
			{
				CreateProfanityList(PendingWhiteList, WhitelistRootNode);
				PendingWhiteList.Empty();
			}

			if (PendingBlackList.Num())
			{
				CreateProfanityList(PendingBlackList, ProfanityRootNode);
				PendingBlackList.Empty();
			}

			if (ProfanityCharacter != PendingProfanityCharacter)
			{
				ProfanityCharacter = PendingProfanityCharacter;
			}

			bUpdateNeeded = false;
		}
		return true;
	}

private:
	void Initialize()
	{
		bIsProcessing = false;
		TimeSinceLastMessage = 0;
	}

	FMessageSanitizerServiceImpl()
		: ProfanityCheckInterval(1.0f)
		, bUpdateNeeded(false)
		, PendingProfanityCharacter(ProfanityCharacter) {}

	void ProcessNextMessage()
	{
		bIsProcessing = true;

		check(MessageQueue.Num() > 0);

		TSharedRef<FFriendChatMessage> NextMessage = MessageQueue[0];

		FOnMessageProcessedEvent MessageSanitizerCallback = FOnMessageProcessedEvent::CreateRaw(this, &FMessageSanitizerServiceImpl::HandleMessageSanitized, NextMessage);
		FSanitizeMessageStruct MessagesToProcess = FSanitizeMessageStruct(NextMessage, MessageSanitizerCallback);

		MessageQueue.RemoveAt(0);

		AsyncTask(
			ENamedThreads::AnyNormalThreadNormalTask,
			[MessagesToProcess]()
			{
				FindProfanity(MessagesToProcess);

				AsyncTask(
					ENamedThreads::GameThread,
					[MessagesToProcess]()
					{
						MessagesToProcess.CompletionDelegate.ExecuteIfBound(true);
					});
			});
	}

	void HandleMessageSanitized(bool bSuccess, TSharedRef<FFriendChatMessage> SanitizedMessage)
	{
		OnMessageSanitized().Broadcast(SanitizedMessage);
		bIsProcessing = false;
	}


	static void FindProfanity(FSanitizeMessageStruct MessageToSanitize)
	{
		FString MessageString = MessageToSanitize.MessageContainer->Message.ToString();
		PreProcessMessage(MessageString);

		MessageToSanitize.MessageContainer->Message = FText::FromString(MessageString);
	}

	static void PreProcessMessage(FString& MessageString)
	{
		int32 MessageLength = MessageString.Len();
		if (MessageLength <= 2)
		{
			return;
		}

		FString TestString = MessageString.ToLower();
		
		int32 StartIndex = 0;

		TArray<bool> ProfanityIndexes;
		ProfanityIndexes.SetNum(MessageLength);

		TArray<int32> ProfanityFoundIndexes;

		bool bCompleted = false;
		while (!bCompleted)
		{
			bool bRunComplete = false;
			int32 StopIndex = StartIndex;
			FProfanityNode* TestNode = &ProfanityRootNode;

			while (!bRunComplete)
			{
				if (StopIndex == MessageLength)
				{
					bCompleted = true;
					bRunComplete = true;
					continue;
				}
				TestNode = FindProfanityUsingTree(TestNode, TestString[StopIndex]);
				if (TestNode == nullptr)
				{
					bRunComplete = true;
				}
				else if (TestNode->bIsEndNode)
				{
					if (!bMatchWholeWords || StopIndex + 1 >= MessageLength || MessageString[StopIndex + 1] == TEXT(' '))
					{
						ProfanityFoundIndexes.Add(StartIndex);

						for (int32 CharIndex = StartIndex; CharIndex < StopIndex + 1; CharIndex++)
						{
							ProfanityIndexes[CharIndex] = true;
						}
					}
				}
				StopIndex++;
			}

			StartIndex++;

			if (bMatchWholeWords)
			{
				while (StartIndex < MessageLength && (MessageString[StartIndex] != TEXT(' ')))
				{
					StartIndex++;
				}
				StartIndex++;
			}

			if (StartIndex >= MessageLength - 2)
			{
				bCompleted = true;
			}
		}

		if (!bMatchWholeWords)
		{
			for (const auto& ProfanityIndex : ProfanityFoundIndexes)
			{
				bool bFoundStart = false;
				StartIndex = ProfanityIndex;

				while (!bFoundStart)
				{
					StartIndex = FMath::Max(StartIndex - 1, 0);

					if (StartIndex == 0)
					{
						bFoundStart = true;
					}
					else if (FChar::IsWhitespace(MessageString[StartIndex]) || FChar::IsLinebreak(MessageString[StartIndex]) || FChar::IsPunct(MessageString[StartIndex]))
					{
						bFoundStart = true;
						StartIndex++;
					}
				}

				bool bFoundEnd = false;
				int32 StopIndex = ProfanityIndex;
				while (!bFoundEnd)
				{
					StopIndex++;
					if (StopIndex == MessageLength || FChar::IsWhitespace(MessageString[StopIndex]) || FChar::IsLinebreak(MessageString[StopIndex]) || FChar::IsPunct(MessageString[StopIndex]))
					{
						bFoundEnd = true;
					}
				}

				FProfanityNode* TestNode = &WhitelistRootNode;
				bool bRunComplete = false;
				int32 TestIndex = StartIndex;
				int32 WordEndIndex = StopIndex;
				bool bFoundInWhiteList = false;

				while (!bRunComplete)
				{
					if (TestIndex == WordEndIndex)
					{
						bCompleted = true;
						bRunComplete = true;
						if (TestNode->bIsEndNode)
						{
							bFoundInWhiteList = true;
						}
						continue;
					}
					TestNode = FindProfanityUsingTree(TestNode, TestString[TestIndex]);

					if (TestNode == nullptr)
					{
						bRunComplete = true;
					}
					TestIndex++;
				}

				if (bFoundInWhiteList)
				{
					for (int32 Index = StartIndex; Index < StopIndex; Index++)
					{
						ProfanityIndexes[Index] = false;
					}
				}
			}
		}

		for (int32 Index = 0; Index < MessageLength; Index++)
		{
			if (ProfanityIndexes[Index])
			{
				FMemory::Memcpy(&MessageString[Index], &ProfanityCharacter, sizeof(TCHAR));
			}
		}
	}

	static FProfanityNode* FindProfanityUsingTree(FProfanityNode* CurrentNode, const TCHAR& TestChar)
	{
		for (auto& Node : CurrentNode->ChildNodes)
		{
			if (Node.Character == TestChar)
			{
				return &Node;
			}
		}
		return nullptr;
	}

	static void CreateProfanityList(TArray<FString>& WordList, FProfanityNode& WordNode)
	{
		int32 nodecount = 0;

		for (const auto& Word : WordList)
		{
			bool bWordInserted = false;
			FProfanityNode* InsertNode = &WordNode;

			int32 WordIndex = 0;
			while (!bWordInserted)
			{
				bool bFoundNode = false;

				for (auto& ChildNode : InsertNode->ChildNodes)
				{
					if (ChildNode.Character == Word[WordIndex])
					{
						bFoundNode = true;
						InsertNode = &ChildNode;
						break;
					}
				}

				if (!bFoundNode)
				{
					FProfanityNode* NewNode = new FProfanityNode(Word[WordIndex]);
					InsertNode->ChildNodes.Add(*NewNode);
					InsertNode = &InsertNode->ChildNodes.Last();
					nodecount++;
				}

				WordIndex++;
				if (WordIndex == Word.Len())
				{
					InsertNode->bIsEndNode = true;
					bWordInserted = true;
				}
			}
		}
	}

private:
	bool bIsProcessing;
	float TimeSinceLastMessage;

	float ProfanityCheckInterval;

	bool bUpdateNeeded;

	FMessageSanitizedEvent MessageSanitizedDelegate;

	TArray<TSharedRef<FFriendChatMessage>> MessageQueue;

	TArray<FString> PendingBlackList;
	TArray<FString> PendingWhiteList;
	TCHAR PendingProfanityCharacter;

	static TCHAR ProfanityCharacter;

	static FThreadSafeBool bMatchWholeWords;

	static FProfanityNode ProfanityRootNode;
	static FProfanityNode WhitelistRootNode;

	friend FMessageSanitizerServiceFactory;
};

TCHAR FMessageSanitizerServiceImpl::ProfanityCharacter = (TCHAR)9829;
FProfanityNode FMessageSanitizerServiceImpl::ProfanityRootNode(*TEXT("R"));
FProfanityNode FMessageSanitizerServiceImpl::WhitelistRootNode(*TEXT("R"));
FThreadSafeBool FMessageSanitizerServiceImpl::bMatchWholeWords = false;

TSharedRef<FMessageSanitizerService> FMessageSanitizerServiceFactory::Create()
{
	TSharedRef<FMessageSanitizerServiceImpl> MessageSanitizerService(new FMessageSanitizerServiceImpl());
	MessageSanitizerService->Initialize();
	return MessageSanitizerService;
}

#undef LOCTEXT_NAMESPACE
