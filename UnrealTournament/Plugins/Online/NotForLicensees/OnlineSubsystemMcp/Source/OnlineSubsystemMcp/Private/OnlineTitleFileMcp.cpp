#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineTitleFileMcp.h"

void FTitleFileMcpAsyncLoadAndVerify::DoWork()
{
	// load file from disk
	bool bLoadedFile = false;

	FArchive* Reader = IFileManager::Get().CreateFileReader(*FileName, FILEREAD_Silent);
	if (Reader)
	{
		int64 SizeToRead = Reader->TotalSize();
		FileData.Reset(SizeToRead);
		FileData.AddUninitialized(SizeToRead);

		uint8* FileDataPtr = FileData.GetData();

		static const int64 ChunkSize = 100 * 1024;

		int64 TotalBytesRead = 0;
		while (SizeToRead > 0)
		{
			int64 Val = FMath::Min(SizeToRead, ChunkSize);
			Reader->Serialize(FileDataPtr + TotalBytesRead, Val);
			BytesRead->Add(Val);
			TotalBytesRead += Val;
			SizeToRead -= Val;
		}

		ensure(SizeToRead == 0 && Reader->TotalSize() == TotalBytesRead);
		bLoadedFile = Reader->Close();
		delete Reader;
	}

	// verify hash of file if it exists
	if (bLoadedFile)
	{
		UE_LOG_ONLINE(Verbose, TEXT("ReadFile request. Local file read from cache =%s"), *FileName);
		if (HashType == NAME_SHA1)
		{
			bHashesMatched = IsValidSHA1(ExpectedHash, FileData);
		}
		else if (HashType == NAME_SHA256)
		{
			bHashesMatched = IsValidSHA256(ExpectedHash, FileData);
		}
	}
	else
	{
		UE_LOG_ONLINE(Verbose, TEXT("Local file (%s) not cached locally"), *FileName);
	}
	if (!bHashesMatched)
	{
		// Empty local that was loaded
		FileData.Empty();
	}
}

bool FTitleFileMcpAsyncLoadAndVerify::IsValidSHA1(const FString& Hash, const TArray<uint8>& Source) const
{
	uint8 LocalHash[20];
	FSHA1::HashBuffer(Source.GetData(), Source.Num(), LocalHash);
	// concatenate 20 bye SHA1 hash to string
	FString LocalHashStr;
	for (int Idx = 0; Idx < 20; Idx++)
	{
		LocalHashStr += FString::Printf(TEXT("%02x"), LocalHash[Idx]);
	}
	return Hash == LocalHashStr;
}

bool FTitleFileMcpAsyncLoadAndVerify::IsValidSHA256(const FString& Hash, const TArray<uint8>& Source) const
{
	FSHA256Signature Signature;
	if (FPlatformMisc::GetSHA256Signature(Source.GetData(), Source.Num(), Signature))
	{
		return Signature.ToString() == Hash;
	}
	return false;
}

FOnlineTitleFileMcp::FOnlineTitleFileMcp(FOnlineSubsystemMcp* InSubsystem)
	: FGameServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineTitleFileMcp")),
	  EnumerateFilesUrl(TEXT("/api/cloudstorage/system")),
	  FileUrl(TEXT("/api/cloudstorage/system/`filename")),
	  bCacheFiles(false),
	  bPlatformSupportsSHA256(false)
{
	GConfig->GetString(*IniSectionName, TEXT("EnumerateFilesUrl"), EnumerateFilesUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("FileUrl"), FileUrl, GEngineIni);
	GConfig->GetBool(*IniSectionName, TEXT("bCacheFiles"), bCacheFiles, GEngineIni);
	GConfig->GetBool(*IniSectionName, TEXT("bPlatformSupportsSHA256"), bPlatformSupportsSHA256, GEngineIni);
}

void FOnlineTitleFileMcp::PreUnload()
{
	FGameServiceMcp::PreUnload();

	for (const auto& Pair : FileRequests)
	{
		if (Pair.Key.IsValid())
		{
			Pair.Key->CancelRequest();
		}
	}
	FileRequests.Empty();

	for (const auto& Pair : FileProgressRequestsMap)
	{
		if (Pair.Key.IsValid())
		{
			Pair.Key->CancelRequest();
		}
	}
	FileProgressRequestsMap.Empty();

	for (const auto& Pair : EnumerateFilesRequests)
	{
		if (Pair.Key.IsValid())
		{
			Pair.Key->CancelRequest();
		}
	}
	EnumerateFilesRequests.Empty();
}

bool FOnlineTitleFileMcp::GetFileContents(const FString& FileName, TArray<uint8>& FileContents)
{
	const TArray<FCloudFile>* FilesPtr = &Files;
	if (FilesPtr != NULL)
	{
		for (TArray<FCloudFile>::TConstIterator It(*FilesPtr); It; ++It)
		{
			if (It->FileName == FileName)
			{
				FileContents = It->Data;
				return true;
			}
		}
	}
	return false;
}

bool FOnlineTitleFileMcp::ClearFiles()
{
	for (int Idx = 0; Idx < Files.Num(); Idx++)
	{
		if (Files[Idx].AsyncState == EOnlineAsyncTaskState::InProgress)
		{
			UE_LOG_ONLINE(Warning, TEXT("Cant clear files. Pending file op for %s"), *Files[Idx].FileName);
			return false;
		}
	}
	// remove all cached file entries
	Files.Empty();
	return true;
}

bool FOnlineTitleFileMcp::ClearFile(const FString& FileName)
{
	for (int Idx = 0; Idx < Files.Num(); Idx++)
	{
		if (Files[Idx].FileName == FileName)
		{
			if (Files[Idx].AsyncState == EOnlineAsyncTaskState::InProgress)
			{
				UE_LOG_ONLINE(Warning, TEXT("Cant clear file. Pending file op for %s"), *Files[Idx].FileName);
				return false;
			}
			else
			{
				Files.RemoveAt(Idx);
				return true;
			}
		}
	}
	return false;
}

void FOnlineTitleFileMcp::DeleteCachedFiles(bool bSkipEnumerated)
{
	TArray<FString> CachedFiles;
	IFileManager::Get().FindFiles(CachedFiles, *(GetLocalCachePath() / TEXT("*")), true, false);

	for (auto CachedFile : CachedFiles)
	{
		bool bSkip = bSkipEnumerated && GetCloudFileHeader(CachedFile);
		if (!bSkip)
		{
			IFileManager::Get().Delete(*GetLocalFilePath(CachedFile), false, true);
		}
	}
}

bool FOnlineTitleFileMcp::EnumerateFiles(const FPagedQuery& Page)
{
	FString ErrorStr;
	bool bStarted = false;

	// Make sure an enumeration request  is not currently pending
	if (EnumerateFilesRequests.Num() > 0)
	{
		ErrorStr = TEXT("Request already in progress.");
	}
	else
	{
		// Create the Http request and add to pending request list
		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		EnumerateFilesRequests.Add(HttpRequest, Page);

		FString EnumerateUrl = GetBaseUrl() + EnumerateFilesUrl;
		EnumerateUrl = AppendPageUrl(EnumerateUrl, Page);
		HttpRequest->SetURL(EnumerateUrl);
		HttpRequest->SetVerb(TEXT("GET"));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineTitleFileMcp::EnumerateFiles_HttpRequestComplete);

		bStarted = McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest, ErrorStr);
	}
	if (!bStarted)
	{
		UE_LOG_ONLINE(Warning, TEXT("EnumerateFiles request failed. %s"), *ErrorStr);
		TriggerOnEnumerateFilesCompleteDelegates(false);
	}
	return bStarted;
}

void FOnlineTitleFileMcp::GetFileList(TArray<FCloudFileHeader>& OutFiles)
{
	TArray<FCloudFileHeader>* FilesPtr = &FileHeaders;
	if (FilesPtr != NULL)
	{
		OutFiles = *FilesPtr;
	}
	else
	{
		OutFiles.Empty();
	}
}

bool FOnlineTitleFileMcp::ReadFile(const FString& FileName)
{
	bool bStarted = false;

	FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(FileName);

	// Make sure valid filename was specified3
	if (FileName.IsEmpty() || FileName.Contains(TEXT(" ")))
	{
		UE_LOG_ONLINE(Warning, TEXT("Invalid filename filename=%s"), *FileName);
		TriggerOnReadFileCompleteDelegates(false, FileName);
		return false;
	}


	// Make sure a file request for this file is not currently pending
	for (const auto& Pair : FileRequests)
	{
		if (Pair.Value == FPendingFileRequest(FileName))
		{
			UE_LOG_ONLINE(Verbose, TEXT("ReadFileRemote is already in progress for (%s)"), *FileName);
			return true;
		}
	}


	FCloudFile* CloudFile = GetCloudFile(FileName, true);
	if (CloudFile->AsyncState == EOnlineAsyncTaskState::InProgress)
	{
		UE_LOG_ONLINE(Verbose, TEXT("ReadFile is already in progress for (%s)"), *FileName);
		return true;
	}

	if (bCacheFiles)
	{
		// Try to read this from the cache if possible
		bStarted = StartReadFileLocal(FileName);
	}
	if (!bStarted)
	{
		// Failed locally (means not on disk) so fetch from server
		bStarted = ReadFileRemote(FileName);
	}

	if (!bStarted || CloudFile->AsyncState == EOnlineAsyncTaskState::Failed)
	{
		UE_LOG_ONLINE(Warning, TEXT("ReadFile request failed for file (%s)"), *FileName);
		TriggerOnReadFileCompleteDelegates(false, FileName);
	}
	else if (CloudFile->AsyncState == EOnlineAsyncTaskState::Done)
	{
		TriggerOnReadFileCompleteDelegates(true, FileName);
	}
	return bStarted;
}

void FOnlineTitleFileMcp::Tick(float DeltaTime)
{
	TArray<int32> ItemsToRemove;
	ItemsToRemove.Reserve(AsyncLocalReads.Num());
	// Check for any completed tasks
	for (int32 TaskIdx = 0; TaskIdx < AsyncLocalReads.Num(); TaskIdx++)
	{
		FTitleAsyncReadData& Task = AsyncLocalReads[TaskIdx];
		if (Task.AsyncTask->IsDone())
		{
			FinishReadFileLocal(Task.AsyncTask->GetTask());
			ItemsToRemove.Add(TaskIdx);
			UE_LOG_ONLINE(VeryVerbose, TEXT("Title Task Complete: %s"), *Task.Filename);
		}
		else
		{
			const int64 NewValue = Task.BytesRead.GetValue();
			if (NewValue != Task.LastBytesRead)
			{
				Task.LastBytesRead = NewValue;
				TriggerOnReadFileProgressDelegates(Task.Filename, NewValue);
			}
		}
	}

	// Clean up any tasks that were completed
	for (int32 ItemIdx = ItemsToRemove.Num() - 1; ItemIdx >= 0; ItemIdx--)
	{
		const int32 TaskIdx = ItemsToRemove[ItemIdx];
		FTitleAsyncReadData& TaskToDelete = AsyncLocalReads[TaskIdx];
		UE_LOG_ONLINE(VeryVerbose, TEXT("Title Task Removal: %s read: %lld"), *TaskToDelete.Filename, TaskToDelete.BytesRead.GetValue());
		delete TaskToDelete.AsyncTask;
		AsyncLocalReads.RemoveAtSwap(TaskIdx);
	}
}

bool FOnlineTitleFileMcp::StartReadFileLocal(const FString& FileName)
{
	UE_LOG_ONLINE(VeryVerbose, TEXT("StartReadFile %s"), *FileName);
	bool bStarted = false;
	FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(FileName);
	if (CloudFileHeader != nullptr)
	{
		// Mark file entry as in progress
		FCloudFile* CloudFile = GetCloudFile(FileName, true);
		CloudFile->AsyncState = EOnlineAsyncTaskState::InProgress;
		if (CloudFileHeader->Hash.IsEmpty())
		{
			UE_LOG_ONLINE(Warning, TEXT("Requested file (%s) is missing a hash, so can't be verified"), *FileName);
		}
		FTitleAsyncReadData* NewItem = new FTitleAsyncReadData();
		NewItem->Filename = FileName;

		// Create the async task and start it
		NewItem->AsyncTask = new FAsyncTask<FTitleFileMcpAsyncLoadAndVerify>(FileName, GetLocalFilePath(FileName), CloudFileHeader->Hash, CloudFileHeader->HashType, &NewItem->BytesRead);

		AsyncLocalReads.Add(NewItem);
		NewItem->AsyncTask->StartBackgroundTask();
		bStarted = true;
	}
	return bStarted;
}

void FOnlineTitleFileMcp::FinishReadFileLocal(FTitleFileMcpAsyncLoadAndVerify& AsyncLoad)
{
	UE_LOG_ONLINE(VeryVerbose, TEXT("FinishReadFileLocal %s"), *AsyncLoad.OriginalFileName);
	FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(AsyncLoad.OriginalFileName);
	FCloudFile* CloudFile = GetCloudFile(AsyncLoad.OriginalFileName, true);
	if (CloudFileHeader != nullptr && CloudFile != nullptr)
	{
		// if hash matches then just use the local file
		if (AsyncLoad.bHashesMatched)
		{
			UE_LOG_ONLINE(Verbose, TEXT("Local file hash matches cloud header. No need to download for filename=%s"), *AsyncLoad.OriginalFileName);
			CloudFile->Data = AsyncLoad.FileData;
			CloudFile->AsyncState = EOnlineAsyncTaskState::Done;
			TriggerOnReadFileProgressDelegates(AsyncLoad.OriginalFileName, static_cast<uint64>(AsyncLoad.BytesRead->GetValue()));
			TriggerOnReadFileCompleteDelegates(true, AsyncLoad.OriginalFileName);
		}
		else
		{
			// Request it from server
			ReadFileRemote(AsyncLoad.OriginalFileName);
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("ReadFile request failed for file (%s)"), *AsyncLoad.OriginalFileName);
		TriggerOnReadFileCompleteDelegates(false, AsyncLoad.OriginalFileName);
	}
}

bool FOnlineTitleFileMcp::ReadFileRemote(const FString& FileName)
{
	UE_LOG_ONLINE(VeryVerbose, TEXT("ReadFileRemote %s"), *FileName);

	bool bStarted = false;
	FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(FileName);
	if (CloudFileHeader != nullptr)
	{
		FCloudFile* CloudFile = GetCloudFile(FileName, true);
		CloudFile->Data.Empty();
		CloudFile->AsyncState = EOnlineAsyncTaskState::InProgress;

		// Create the Http request and add to pending request list
		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		FileRequests.Add(HttpRequest, FPendingFileRequest(FileName));
		FileProgressRequestsMap.Add(HttpRequest, FPendingFileRequest(FileName));

		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineTitleFileMcp::ReadFile_HttpRequestComplete);
		HttpRequest->OnRequestProgress().BindRaw(this, &FOnlineTitleFileMcp::ReadFile_HttpRequestProgress);
		FString RequestUrl;
		// Grab the file from the specified URL if that was set, otherwise use the old method that hits the game service
		if (CloudFileHeader != nullptr && !CloudFileHeader->URL.IsEmpty())
		{
			RequestUrl = CloudFileHeader->URL;
		}
		else
		{
			RequestUrl = GetBaseUrl() + FileUrl.Replace(TEXT("`filename"), *FileName);
		}
		HttpRequest->SetURL(RequestUrl);
		HttpRequest->SetVerb(TEXT("GET"));
		bStarted = McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest, RequestUrl);

		if (!bStarted)
		{
			UE_LOG_ONLINE(Error, TEXT("Unable to start the HTTP request to fetch file (%s)"), *FileName);
		}
	}
	else
	{
		UE_LOG_ONLINE(Error, TEXT("No cloud file header entry for filename=%s."), *FileName);
	}
	return bStarted;
}

void FOnlineTitleFileMcp::EnumerateFiles_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineTitleFile.EnumerateFiles"));

	const FPagedQuery& PendingOp = EnumerateFilesRequests.FindRef(HttpRequest);
	EnumerateFilesRequests.Remove(HttpRequest);

	bool bResult = false;
	FString ErrorStr;
	FString ResponseStr = HttpResponse->GetContentAsString();
	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		UE_LOG_ONLINE(Verbose, TEXT("EnumerateFiles request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		if (PendingOp.Start == 0)
		{
			FileHeaders.Empty();
		}

		if (!ResponseStr.StartsWith(TEXT("[")))
		{
			ResponseStr = TEXT("[") + ResponseStr + TEXT("]");
		}

		ResponseStr = TEXT("{\"files\":") + ResponseStr + TEXT("}");

		// Create the Json parser
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> JsonReader = TJsonReaderFactory<>::Create(ResponseStr);

		if (FJsonSerializer::Deserialize(JsonReader, JsonObject) && JsonObject.IsValid())
		{
			// Parse the array of file headers
			TArray<TSharedPtr<FJsonValue>> JsonFileHeaders = JsonObject->GetArrayField(TEXT("files"));
			for (TArray<TSharedPtr<FJsonValue>>::TConstIterator It(JsonFileHeaders); It; ++It)
			{
				TSharedPtr<FJsonObject> JsonFileHeader = (*It)->AsObject();
				if (JsonFileHeader.IsValid())
				{
					FCloudFileHeader FileHeader;
					if (JsonFileHeader->HasField(TEXT("hash")))
					{
						FileHeader.Hash = JsonFileHeader->GetStringField(TEXT("hash"));
						FileHeader.HashType = FileHeader.Hash.IsEmpty() ? NAME_None : NAME_SHA1;
					}
					// This one takes priority over the old SHA1 hash if present (requires platform support)
					if (bPlatformSupportsSHA256 && JsonFileHeader->HasField(TEXT("hash256")))
					{
						FString Hash256 = JsonFileHeader->GetStringField(TEXT("hash256"));
						if (!Hash256.IsEmpty())
						{
							FileHeader.Hash = Hash256;
							FileHeader.HashType = FileHeader.Hash.IsEmpty() ? NAME_None : NAME_SHA256;
						}
					}
					if (JsonFileHeader->HasField(TEXT("uniqueFilename")))
					{
						FileHeader.DLName = JsonFileHeader->GetStringField(TEXT("uniqueFilename"));
					}
					if (JsonFileHeader->HasField(TEXT("filename")))
					{
						FileHeader.FileName = JsonFileHeader->GetStringField(TEXT("filename"));
					}
					if (JsonFileHeader->HasField(TEXT("length")))
					{
						FileHeader.FileSize = FMath::TruncToInt(JsonFileHeader->GetNumberField(TEXT("length")));
					}
					if (JsonFileHeader->HasField(TEXT("URL")))
					{
						FileHeader.URL = GetBaseUrl() + JsonFileHeader->GetStringField(TEXT("URL"));
					}

					if (FileHeader.FileName.IsEmpty())
					{
						FileHeader.FileName = FileHeader.DLName;
					}

					if (FileHeader.Hash.IsEmpty() || (FileHeader.DLName.IsEmpty() && FileHeader.URL.IsEmpty()) || FileHeader.HashType == NAME_None)
					{
						UE_LOG_ONLINE(Warning, TEXT("Invalid file entry hash=%s hashType=%s dlname=%s filename=%s URL=%s"), *FileHeader.Hash, *FileHeader.HashType.ToString(), *FileHeader.DLName, *FileHeader.FileName, *FileHeader.URL);
					}
					else
					{
						int32 FoundIdx = INDEX_NONE;
						for (int32 Idx = 0; Idx < FileHeaders.Num(); Idx++)
						{
							const FCloudFileHeader& ExistingFile = FileHeaders[Idx];
							if (ExistingFile.DLName == FileHeader.DLName)
							{
								FoundIdx = Idx;
								break;
							}
						}
						if (FoundIdx != INDEX_NONE)
						{
							FileHeaders[FoundIdx] = FileHeader;
						}
						else
						{
							FileHeaders.Add(FileHeader);
						}
					}
				}
				bResult = true;
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("EnumerateFiles request failed. %s"), *ErrorStr);
	}
	else
	{
		// Everything went ok, so we can remove any cached files that are not in the current list
		DeleteCachedFiles(true);
	}

	TriggerOnEnumerateFilesCompleteDelegates(bResult);
}

void FOnlineTitleFileMcp::ReadFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineTitleFile.ReadFile"));

	bool bResult = false;
	FString ErrorStr;
	FMcpQueryResult McpResult;

	// should have a pending Http request
	FPendingFileRequest PendingRequest = FileRequests.FindChecked(HttpRequest);
	FileRequests.Remove(HttpRequest);
	// remove from progress updates
	FileProgressRequestsMap.Remove(HttpRequest);
	HttpRequest->OnRequestProgress().Unbind();

	// Cloud file being operated on
	FCloudFile* CloudFile = GetCloudFile(PendingRequest.FileName, true);
	CloudFile->AsyncState = EOnlineAsyncTaskState::Failed;
	CloudFile->Data.Empty();

	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		UE_LOG_ONLINE(Verbose, TEXT("ReadFile request complete. url=%s code=%d"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode());

		// update the memory copy of the file with data that was just downloaded
		CloudFile->AsyncState = EOnlineAsyncTaskState::Done;
		CloudFile->Data = HttpResponse->GetContent();

		if (bCacheFiles)
		{
			// cache to disk on successful download
			SaveCloudFileToDisk(CloudFile->FileName, CloudFile->Data);
		}

		bResult = true;
	}
	else
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("EnumerateFiles request failed. %s"), *ErrorStr);
	}
	TriggerOnReadFileCompleteDelegates(bResult, PendingRequest.FileName);
}

void FOnlineTitleFileMcp::ReadFile_HttpRequestProgress(FHttpRequestPtr HttpRequest, int32 BytesSent, int32 BytesReceived)
{
	FPendingFileRequest PendingRequest = FileProgressRequestsMap.FindChecked(HttpRequest);
	// Just forward this to anyone that is listening
	TriggerOnReadFileProgressDelegates(PendingRequest.FileName, BytesReceived);
}

FCloudFile* FOnlineTitleFileMcp::GetCloudFile(const FString& FileName, bool bCreateIfMissing)
{
	FCloudFile* CloudFile = NULL;
	for (int Idx = 0; Idx < Files.Num(); Idx++)
	{
		if (Files[Idx].FileName == FileName)
		{
			CloudFile = &Files[Idx];
			break;
		}
	}
	if (CloudFile == NULL && bCreateIfMissing)
	{
		CloudFile = new(Files)FCloudFile(FileName);
	}
	return CloudFile;
}

FCloudFileHeader* FOnlineTitleFileMcp::GetCloudFileHeader(const FString& FileName)
{
	FCloudFileHeader* CloudFileHeader = NULL;

	for (int Idx = 0; Idx < FileHeaders.Num(); Idx++)
	{
		if (FileHeaders[Idx].DLName == FileName)
		{
			CloudFileHeader = &FileHeaders[Idx];
			break;
		}
	}

	return CloudFileHeader;
}

void FOnlineTitleFileMcp::SaveCloudFileToDisk(const FString& Filename, const TArray<uint8>& Data)
{
	// save local disk copy as well
	FString LocalFilePath = GetLocalFilePath(Filename);
	bool bSavedLocal = FFileHelper::SaveArrayToFile(Data, *LocalFilePath);
	if (bSavedLocal)
	{
		UE_LOG_ONLINE(Verbose, TEXT("WriteUserFile request complete. Local file cache updated =%s"), *LocalFilePath);
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("WriteUserFile request complete. Local file cache failed to update =%s"), *LocalFilePath);
	}
}
