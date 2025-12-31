#include "OnlineSubsystemMcpPCH.h"
#include "OnlineSubsystemMcpPrivate.h"
#include "OnlineUserCloudMcp.h"

static FString HashFile(uint8* FileData, uint32 DataSize)
{
	uint8 LocalHash[20];
	FSHA1::HashBuffer(FileData, DataSize, LocalHash);
	// concatenate 20 bye SHA1 hash to string
	FString LocalHashStr;
	for (int Idx = 0; Idx < 20; Idx++)
	{
		LocalHashStr += FString::Printf(TEXT("%02x"), LocalHash[Idx]);
	}
	return LocalHashStr;
}

FOnlineUserCloudMcp::FOnlineUserCloudMcp(FOnlineSubsystemMcp* InSubsystem)
	: FGameServiceMcp(InSubsystem, TEXT("OnlineSubsystemMcp.OnlineUserCloudMcp")),
	  EnumerateUserFilesUrl(TEXT("/api/cloudstorage/user/`id")),
	  UserFileUrl(TEXT("/api/cloudstorage/user/`id/`filename")),
	  WriteUserFileUrl(TEXT("/api/cloudstorage/user/`id/`filename")),
	  RequestUsageInfoUrl(TEXT("/api/cloudstorage/storage/`id/info"))
{
	GConfig->GetString(*IniSectionName, TEXT("EnumerateUserFilesUrl"), EnumerateUserFilesUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("UserFileUrl"), UserFileUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("WriteUserFileUrl"), WriteUserFileUrl, GEngineIni);
	GConfig->GetString(*IniSectionName, TEXT("RequestUsageInfoUrl"), RequestUsageInfoUrl, GEngineIni);
	GConfig->GetBool(*IniSectionName, TEXT("bCacheFiles"), bCacheFiles, GEngineIni);
}

bool FOnlineUserCloudMcp::GetFileContents(const FUniqueNetId& UserId, const FString& FileName, TArray<uint8>& FileContents)
{
	const FCloudFile* CloudFile = GetCloudFile(UserId, FileName, false);
	if (CloudFile && CloudFile->AsyncState == EOnlineAsyncTaskState::Done)
	{
		FileContents = CloudFile->Data;
		return true;
	}
	return false;
}

bool FOnlineUserCloudMcp::ClearFiles(const FUniqueNetId& UserId)
{
	TArray<FCloudFile> UserFiles = Files.FindRef(FUniqueNetIdString(UserId));

	for (int Idx = 0; Idx < UserFiles.Num(); Idx++)
	{
		if (UserFiles[Idx].AsyncState == EOnlineAsyncTaskState::InProgress)
		{
			UE_LOG_ONLINE(Warning, TEXT("Cant clear files. Pending file op for %s"), *UserFiles[Idx].FileName);
			return false;
		}
	}
	// remove all cached file entries
	Files.Empty();
	return true;
}

bool FOnlineUserCloudMcp::ClearFile(const FUniqueNetId& UserId, const FString& FileName)
{
	TArray<FCloudFile> UserFiles = Files.FindRef(FUniqueNetIdString(UserId));

	for (int Idx = 0; Idx < UserFiles.Num(); Idx++)
	{
		if (UserFiles[Idx].FileName == FileName)
		{
			if (UserFiles[Idx].AsyncState == EOnlineAsyncTaskState::InProgress)
			{
				UE_LOG_ONLINE(Warning, TEXT("Cant clear file. Pending file op for %s"), *UserFiles[Idx].FileName);
				return false;
			}
			else
			{
				UserFiles.RemoveAt(Idx);
				return true;
			}
		}
	}
	return false;
}

void FOnlineUserCloudMcp::EnumerateUserFiles(const FUniqueNetId& UserId)
{
	FString ErrorStr;
	FPendingUserRequest PendingRequest(UserId);
	if (UserId.IsValid())
	{
		for (const TPair<FHttpRequestPtr, FPendingUserRequest>& Pair : EnumerateUserFilesRequests)
		{
			if (Pair.Value == PendingRequest) // This is how decomp does it, might be better to compare UserId directly (and that way we wouldn't need to create the request before it's actually used)
			{
				ErrorStr = FString::Printf(TEXT("Already pending for user=%s"), *UserId.ToString());
				break;
			}
		}
	}
	else
	{
		ErrorStr = TEXT("Invalid userid");
	}

	bool bSuccess = false;
	if (ErrorStr.IsEmpty())
	{
		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		EnumerateUserFilesRequests.Add(HttpRequest, PendingRequest);
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUserCloudMcp::EnumerateUserFiles_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + EnumerateUserFilesUrl.Replace(TEXT("`id"), *UserId.ToString()));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting EnumerateUserFiles request."));

		if (McpSubsystem->IsServer())
		{
			bSuccess = McpSubsystem->ProcessRequestAsClient(*this, McpSubsystem->GetClientId(), HttpRequest, ErrorStr);
		}
		else
		{
			bSuccess = McpSubsystem->ProcessRequestAsUser(*this, UserId, HttpRequest, ErrorStr);
		}

		if (!bSuccess) EnumerateUserFilesRequests.Remove(HttpRequest);
	}

	if (!bSuccess)
	{
		UE_LOG_ONLINE(Warning, TEXT("EnumerateUserFiles request failed. %s"), *ErrorStr);
		TriggerOnEnumerateUserFilesCompleteDelegates(false, UserId);
	}
}

void FOnlineUserCloudMcp::GetUserFileList(const FUniqueNetId& UserId, TArray<FCloudFileHeader>& UserFiles)
{
	TArray<FCloudFileHeader>* UserFileHeaders = FileHeaders.Find(FUniqueNetIdString(UserId));
	if (UserFileHeaders == nullptr)
	{
		UserFiles.Empty();
	}
	else
	{
		UserFiles = *UserFileHeaders;
	}
}

bool FOnlineUserCloudMcp::ReadUserFile(const FUniqueNetId& UserId, const FString& FileName)
{
	FString ErrorStr;
	FPendingUserRequest PendingRequest(UserId);

	if (UserId.IsValid())
	{
		if (!FileName.IsEmpty() && !FileName.Contains(TEXT(" ")))
		{
			for (const TPair<FHttpRequestPtr, FPendingUserFileRequest>& Pair : UserFileOpRequests)
			{
				if (Pair.Value == PendingRequest && Pair.Value.FileName == FileName)
				{
					ErrorStr = FString::Printf(TEXT("File request already pending for user=%s"), *UserId.ToDebugString());
					break;
				}
			}
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid filename user=%s filename=%s"), *UserId.ToDebugString(), *FileName);
		}
	}
	else
	{
		ErrorStr = TEXT("Invalid userid");
	}

	bool bSuccess = false;

	if (ErrorStr.IsEmpty())
	{
		FCloudFile* CloudFile = GetCloudFile(UserId, FileName, true);
		CloudFile->AsyncState = EOnlineAsyncTaskState::InProgress;

		if (bCacheFiles)
		{
			// load file from disk		
			FString LocalFilePath = GetLocalFilePath(UserId, FileName);
			bool bLoadedFile = FFileHelper::LoadFileToArray(CloudFile->Data, *LocalFilePath, FILEREAD_Silent);
			if (bLoadedFile)
			{
				UE_LOG_ONLINE(Verbose, TEXT("ReadUserFile request. Local file read from cache =%s"), *LocalFilePath);

				FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(UserId, FileName);
				if (CloudFileHeader && !CloudFileHeader->Hash.IsEmpty())
				{
					FString LocalHashStr = HashFile(CloudFile->Data.GetData(), CloudFile->Data.Num());
					if (LocalHashStr == CloudFileHeader->Hash)
					{
						UE_LOG_ONLINE(Verbose, TEXT("Local file hash matches cloud header. No need to download for user=%s filename=%s"), *UserId.ToDebugString(), *FileName);
						CloudFile->AsyncState = EOnlineAsyncTaskState::Done;
						TriggerOnReadUserFileCompleteDelegates(true, UserId, FileName);
						return true;
					}
					else
					{
						CloudFile->Data.Empty();
					}
				}
			}
			else
			{
				UE_LOG_ONLINE(Verbose, TEXT("ReadUserFile request. Local file failed to read from cache =%s"), *LocalFilePath);
				CloudFile->Data.Empty();
			}
		}

		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserFileOpRequests.Add(HttpRequest, FPendingUserFileRequest(UserId, FileName));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUserCloudMcp::ReadUserFile_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + UserFileUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`filename"), *FileName));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting ReadUserFile request. filename=%s"), *FileName);

		bSuccess = McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr);

		if (!bSuccess)
		{
			UserFileOpRequests.Remove(HttpRequest);
		}
	}

	if (!bSuccess)
	{
		UE_LOG_ONLINE(Warning, TEXT("ReadUserFile request failed. %s"), *ErrorStr);
		TriggerOnReadUserFileCompleteDelegates(bSuccess, UserId, FileName);
	}
	return bSuccess;
}

bool FOnlineUserCloudMcp::WriteUserFile(const FUniqueNetId& UserId, const FString& FileName, TArray<uint8>& FileContents)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}
	else if (FileName.IsEmpty() || FileName.Contains(TEXT(" ")))
	{
		ErrorStr = FString::Printf(TEXT("Invalid filename filename=%s"), *FileName);
	}
	else if (GetCloudFile(UserId, FileName)->AsyncState == EOnlineAsyncTaskState::InProgress)
	{
		ErrorStr = FString::Printf(TEXT("File request already pending for user=%s filename=%s"), *UserId.ToDebugString(), *FileName);
	}

	if (ErrorStr.IsEmpty())
	{
		FCloudFile* CloudFile = GetCloudFile(UserId, FileName, true);
		CloudFile->AsyncState = EOnlineAsyncTaskState::InProgress;

		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		UserFileOpRequests.Add(HttpRequest, FPendingUserFileRequest(UserId, FileName));
		UserFilePutRequests.Add(&HttpRequest.Get(), FPendingUserFilePutRequest(UserId, FileName, HttpRequest));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUserCloudMcp::WriteUserFile_HttpRequestComplete);
		HttpRequest->OnRequestProgress().BindRaw(this, &FOnlineUserCloudMcp::WriteUserFile_HttpRequestProgress);
		HttpRequest->SetURL(GetBaseUrl() + WriteUserFileUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`filename"), *FileName));
		HttpRequest->SetVerb(TEXT("PUT"));
		HttpRequest->SetContent(FileContents);

		UE_LOG_ONLINE(Verbose, TEXT("Starting WriteUserFile request. filename=%s"), *FileName);

		if (!McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			UserFileOpRequests.Remove(HttpRequest);
			UserFilePutRequests.Remove(&HttpRequest.Get());
			CloudFile->AsyncState = EOnlineAsyncTaskState::Failed; // Mark as failed - decomp doesn't do this, but it seems like we should
			TriggerOnWriteUserFileCompleteDelegates(false, UserId, FileName);
		}
		return true;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("WriteUserFile request failed. %s"), *ErrorStr);
		TriggerOnWriteUserFileCompleteDelegates(false, UserId, FileName);
		return false;
	}
}

void FOnlineUserCloudMcp::CancelWriteUserFile(const FUniqueNetId& UserId, const FString& FileName)
{
	FString ErrorStr;
	const void* PendingWriteKey = nullptr;
	if (UserId.IsValid())
	{
		if (FileName.IsEmpty() || FileName.Contains(TEXT(" ")))
		{
			ErrorStr = FString::Printf(TEXT("Invalid filename filename=%s"), *FileName);
		}
		else
		{
			for (auto Pair : UserFilePutRequests)
			{
				if (UserId == *Pair.Value.UserId && Pair.Value.FileName == FileName)
				{
					PendingWriteKey = Pair.Key;
					break;
				}
			}

			if (!PendingWriteKey)
			{
				ErrorStr = FString::Printf(TEXT("Cannot find pending request pending for user=%s filename=%s"), *UserId.ToDebugString(), *FileName);
			}
		}
	}
	else
	{
		ErrorStr = TEXT("Invalid userid");
	}

	if (ErrorStr.IsEmpty())
	{
		FPendingUserFilePutRequest PutRequest = UserFilePutRequests.FindAndRemoveChecked(PendingWriteKey);
		PutRequest.HttpRequest->OnProcessRequestComplete().Unbind();
		PutRequest.HttpRequest->OnRequestProgress().Unbind();
		PutRequest.HttpRequest->CancelRequest();
		UserFileOpRequests.Remove(PutRequest.HttpRequest);
		UE_LOG_ONLINE(Verbose, TEXT("Canceled WriteUserFile request. filename=%s"), *FileName);
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("Cancellation of WriteUserFile request failed. %s"), *ErrorStr);
	}
	TriggerOnWriteUserFileCanceledDelegates(ErrorStr.IsEmpty(), UserId, FileName);
}

bool FOnlineUserCloudMcp::DeleteUserFile(const FUniqueNetId& UserId, const FString& FileName, bool bShouldCloudDelete, bool bShouldLocallyDelete)
{
	FString ErrorStr;
	if (bShouldCloudDelete || bShouldLocallyDelete)
	{
		if (!UserId.IsValid())
		{
			ErrorStr = TEXT("Invalid userid");
		}
		else if (FileName.IsEmpty() || FileName.Contains(TEXT(" ")))
		{
			ErrorStr = FString::Printf(TEXT("Invalid filename filename=%s"), *FileName);
		}
		else if (GetCloudFile(UserId, FileName)->AsyncState == EOnlineAsyncTaskState::InProgress)
		{
			ErrorStr = FString::Printf(TEXT("File request already pending for user=%s filename=%s"), *UserId.ToDebugString(), *FileName);
		}
	}
	else
	{
		ErrorStr = TEXT("Nothing to do. Use bShouldCloudDelete or bShouldLocallyDelete");
	}

	if (ErrorStr.IsEmpty())
	{
		ClearFile(UserId, FileName);
		if (bShouldLocallyDelete && bCacheFiles)
		{
			FString LocalFilePath = GetLocalFilePath(UserId, FileName);
			if (IFileManager::Get().Delete(*LocalFilePath))
			{
				UE_LOG_ONLINE(Verbose, TEXT("DeleteUserFile request. Local file deleted from cache =%s"), *LocalFilePath);
			}
			else
			{
				UE_LOG_ONLINE(Verbose, TEXT("DeleteUserFile request. Local file failed to delete from cache =%s"), *LocalFilePath);
			}
		}

		if (bShouldCloudDelete)
		{
			TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
			UserFileOpRequests.Add(HttpRequest, FPendingUserFileRequest(UserId, FileName));
			HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUserCloudMcp::DeleteUserFile_HttpRequestComplete);
			HttpRequest->SetURL(GetBaseUrl() + UserFileUrl.Replace(TEXT("`id"), *UserId.ToString()).Replace(TEXT("`filename"), *FileName));
			HttpRequest->SetVerb(TEXT("DELETE"));

			UE_LOG_ONLINE(Verbose, TEXT("Starting DeleteUserFile request. filename=%s"), *FileName);

			if (!McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
			{
				UserFileOpRequests.Remove(HttpRequest);
			}
			else
			{
				return true;
			}
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("DeleteUserFile request failed. %s"), *ErrorStr);
		TriggerOnDeleteUserFileCompleteDelegates(false, UserId, FileName);
		return false;
	}
	return true;
}

bool FOnlineUserCloudMcp::RequestUsageInfo(const FUniqueNetId& UserId)
{
	FString ErrorStr;
	if (!UserId.IsValid())
	{
		ErrorStr = TEXT("Invalid userid");
	}

	if (ErrorStr.IsEmpty())
	{
		TSharedRef<FOnlineHttpRequest> HttpRequest = CreateOnlineHttpRequest();
		RequestUsageInfoRequests.Add(HttpRequest, FPendingUserRequest(UserId));
		HttpRequest->OnProcessRequestComplete().BindRaw(this, &FOnlineUserCloudMcp::RequestUsageInfo_HttpRequestComplete);
		HttpRequest->SetURL(GetBaseUrl() + RequestUsageInfoUrl.Replace(TEXT("`id"), *UserId.ToString()));
		HttpRequest->SetVerb(TEXT("GET"));

		UE_LOG_ONLINE(Verbose, TEXT("Starting RequestUsageInfo request."));

		if (!McpSubsystem->ProcessRequest(*this, UserId, HttpRequest, ErrorStr))
		{
			RequestUsageInfoRequests.Remove(HttpRequest);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("RequestUsageInfo request failed. %s"), *ErrorStr);
		TriggerOnRequestUsageInfoCompleteDelegates(false, UserId, 0, 0);
		return false;
	}
	return true;
}

void FOnlineUserCloudMcp::DumpCloudState(const FUniqueNetId& UserId)
{
	// Empty
}

void FOnlineUserCloudMcp::DumpCloudFileState(const FUniqueNetId& UserId, const FString& FileName)
{
	// Empty
}

FCloudFile* FOnlineUserCloudMcp::GetCloudFile(const FUniqueNetId& UserId, const FString& FileName, bool bCreateIfMissing)
{
	TArray<FCloudFile>& UserFiles = Files.FindOrAdd(FUniqueNetIdString(UserId));
	for (FCloudFile& File : UserFiles)
	{
		FCloudFile* CloudFile = &File;
		if (CloudFile && CloudFile->FileName == FileName)
		{
			return CloudFile;
		}
	}

	if (bCreateIfMissing)
	{
		FCloudFile* CloudFile = new(UserFiles)FCloudFile();
		CloudFile->FileName = FileName;
		CloudFile->AsyncState = EOnlineAsyncTaskState::NotStarted;
		return CloudFile;
	}

	return nullptr;
}

FCloudFileHeader* FOnlineUserCloudMcp::GetCloudFileHeader(const FUniqueNetId& UserId, const FString& FileName)
{
	TArray<FCloudFileHeader>& UserFileHeaders = FileHeaders.FindOrAdd(FUniqueNetIdString(UserId));
	for (FCloudFileHeader& FileHeader : UserFileHeaders)
	{
		FCloudFileHeader* CloudFileHeader = &FileHeader;
		if (CloudFileHeader && CloudFileHeader->FileName == FileName)
		{
			return CloudFileHeader;
		}
	}
	return nullptr;
}

FString FOnlineUserCloudMcp::GetLocalFilePath(const FUniqueNetId& UserId, const FString& FileName) const
{
	return FPaths::CloudDir() / UserId.ToString() / FileName;
}

void FOnlineUserCloudMcp::SaveCloudFileToDisk(const FUniqueNetIdString& UserId, const FString& Filename, const TArray<uint8>& Data) const
{
	const FString LocalFilePath = GetLocalFilePath(UserId, Filename);
	if (FFileHelper::SaveArrayToFile(Data, *LocalFilePath))
	{
		UE_LOG_ONLINE(Verbose, TEXT("WriteUserFile request complete. Local file cache updated =%s"), *LocalFilePath);
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("WriteUserFile request complete. Local file cache failed to update =%s"), *LocalFilePath);
	}
}

void FOnlineUserCloudMcp::SyncLocalCache(const FUniqueNetId& UserId, const TArray<FCloudFileHeader>& InFileHeaders) const
{
	const FString SearchPath = GetLocalFilePath(UserId, TEXT("*.*"));
	TArray<FString> CacheFilenames;
	IFileManager::Get().FindFiles(CacheFilenames, *SearchPath, true, false);

	for (FString FileName : CacheFilenames)
	{
		bool bFound = false;
		for (const FCloudFileHeader& FileHeader : InFileHeaders)
		{
			FString LocalFilePath = GetLocalFilePath(UserId, FileHeader.FileName);
			if (LocalFilePath == FileName)
			{
				bFound = true;
				break;
			}
		}

		if (!bFound)
		{
			IFileManager::Get().Delete(*FileName);
		}
	}
}

void FOnlineUserCloudMcp::DeleteUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUserCloud.DeleteUserFile"));

	FString ErrorStr;
	FPendingUserFileRequest PendingOp = UserFileOpRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;

	if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("DeleteUserFile request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		const FCloudFileHeader* CloudFileHeader = GetCloudFileHeader(*PendingOp.UserId, PendingOp.FileName);
		FileHeaders.FindOrAdd(*PendingOp.UserId).RemoveSingleSwap(*CloudFileHeader);
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("DeleteUserFile request failed. %s"), *ErrorStr);
	}
	TriggerOnDeleteUserFileCompleteDelegates(ErrorStr.IsEmpty(), *PendingOp.UserId, PendingOp.FileName);
}

void FOnlineUserCloudMcp::EnumerateUserFiles_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUserCloud.EnumerateUserFiles"));

	FPendingUserRequest PendingOp = EnumerateUserFilesRequests.FindAndRemoveChecked(HttpRequest);
	FMcpQueryResult McpResult;
	FString ErrorStr;
	bool bSuccess = false;
	if (!ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		ErrorStr = McpResult.ErrorMessage.ToString();
	}
	else
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("EnumerateUserFiles request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);
		TArray<FCloudFileHeader> LocalFileHeaders;
		if (!ResponseStr.StartsWith(TEXT("["))) ResponseStr = TEXT("[") + ResponseStr + TEXT("]");
		ResponseStr = TEXT("{\"files\":") + ResponseStr + TEXT("}");

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			TArray<TSharedPtr<FJsonValue>> JsonFileHeaders = JsonObject->GetArrayField(TEXT("files"));
			for (const TSharedPtr<FJsonValue>& HeaderPtr : JsonFileHeaders)
			{
				TSharedPtr<FJsonObject> JsonFileHeader = HeaderPtr->AsObject();
				FCloudFileHeader FileHeader;
				JsonFileHeader->TryGetStringField(TEXT("hash"), FileHeader.Hash);
				JsonFileHeader->TryGetStringField(TEXT("filename"), FileHeader.FileName);
				JsonFileHeader->TryGetNumberField(TEXT("length"), FileHeader.FileSize);

				if (!FileHeader.FileName.IsEmpty()) FileHeader.DLName = FileHeader.FileName;

				if (FileHeader.FileName.IsEmpty() && FileHeader.Hash.IsEmpty())
				{
					UE_LOG_ONLINE(Warning, TEXT("Invalid file entry hash=%s dlname=%s filename=%s"), *FileHeader.Hash, *FileHeader.DLName, *FileHeader.FileName);
				}
				else
				{
					LocalFileHeaders.Add(FileHeader);
				}
			}

			bSuccess = true;
			FileHeaders.Add(*PendingOp.UserId, LocalFileHeaders);
			SyncLocalCache(*PendingOp.UserId, LocalFileHeaders);
		}
		else
		{
			ErrorStr = FString::Printf(TEXT("Invalid response payload=%s"), *ResponseStr);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("EnumerateUserFiles request failed. %s"), *ErrorStr);
	}

	TriggerOnEnumerateUserFilesCompleteDelegates(bSuccess, *PendingOp.UserId);
}

void FOnlineUserCloudMcp::ReadUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUserCloud.ReadUserFile"));

	FString ErrorStr;
	FPendingUserFileRequest PendingOp = UserFileOpRequests.FindAndRemoveChecked(HttpRequest);

	FCloudFile* CloudFile = GetCloudFile(*PendingOp.UserId, PendingOp.FileName, true);
	CloudFile->AsyncState = EOnlineAsyncTaskState::Failed;
	CloudFile->Data.Empty();

	FMcpQueryResult McpResult;
	const bool bSuccess = ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult);
	if (bSuccess)
	{
		UE_LOG_ONLINE(Verbose, TEXT("ReadUserFile request complete. url=%s code=%d length=%d type=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), HttpResponse->GetContentLength(), *HttpResponse->GetContentType());

		CloudFile->AsyncState = EOnlineAsyncTaskState::Done;

		CloudFile->Data = HttpResponse->GetContent();
		if (bCacheFiles)
		{
			SaveCloudFileToDisk(*PendingOp.UserId, PendingOp.FileName, CloudFile->Data);
		}
	}

	if (!ErrorStr.IsEmpty())
	{
		UE_LOG_ONLINE(Warning, TEXT("ReadUserFile request failed. %s"), *ErrorStr);
	}

	TriggerOnReadUserFileCompleteDelegates(bSuccess, *PendingOp.UserId, PendingOp.FileName);
}

void FOnlineUserCloudMcp::RequestUsageInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUserCloud.RequestUsageInfo"));

	const FPendingUserRequest& PendingRequest = RequestUsageInfoRequests.FindAndRemoveChecked(HttpRequest);

	FMcpQueryResult McpResult;
	int64 BytesUsed = 0;
	int64 TotalQuota = 0;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("RequestUsageInfo request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseStr);
		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			const TSharedPtr<FJsonValue> JsonTotalQuota = JsonObject->TryGetField(TEXT("totalStorage"));
			if (JsonTotalQuota.IsValid()) JsonTotalQuota->TryGetNumber(TotalQuota);

			const TSharedPtr<FJsonValue> JsonBytesUsed = JsonObject->TryGetField(TEXT("totalStorageUsed"));
			if (JsonBytesUsed.IsValid()) JsonBytesUsed->TryGetNumber(BytesUsed);
		}
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("RequestUsageInfo request failed. %s"), *McpResult.ErrorMessage.ToString());
	}
	TriggerOnRequestUsageInfoCompleteDelegates(McpResult.bSucceeded, *PendingRequest.UserId, BytesUsed, TotalQuota);
}

void FOnlineUserCloudMcp::WriteUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded)
{
	McpSubsystem->TrackRequest(HttpRequest, TEXT("OnlineUserCloud.ReadUserFile"));

	const FPendingUserFilePutRequest& PendingRequest = UserFilePutRequests.FindAndRemoveChecked(HttpRequest.Get());

	FCloudFile* CloudFile = GetCloudFile(*PendingRequest.UserId, PendingRequest.FileName, true);
	CloudFile->AsyncState = EOnlineAsyncTaskState::Failed;
	CloudFile->Data.Empty();

	FMcpQueryResult McpResult;
	if (ProcessConnectionStatus(HttpRequest, HttpResponse, bSucceeded, McpResult))
	{
		const FString ResponseStr = HttpResponse->GetContentAsString();
		UE_LOG_ONLINE(Verbose, TEXT("WriteUserFile request complete. url=%s code=%d response=%s"), *HttpRequest->GetURL(), HttpResponse->GetResponseCode(), *ResponseStr);

		CloudFile->AsyncState = EOnlineAsyncTaskState::Done;
		CloudFile->Data = HttpRequest->GetContent();

		int64 FileSize = 0;
		if (bCacheFiles)
		{
			SaveCloudFileToDisk(*PendingRequest.UserId, PendingRequest.FileName, CloudFile->Data);
			FileSize = IFileManager::Get().FileSize(*GetLocalFilePath(*PendingRequest.UserId, PendingRequest.FileName));
		}

		FCloudFileHeader* UpdatedFileHeader = GetCloudFileHeader(*PendingRequest.UserId, PendingRequest.FileName);
		if (!UpdatedFileHeader)
		{
			UpdatedFileHeader = new (FileHeaders.FindOrAdd(*PendingRequest.UserId)) FCloudFileHeader();
		}

		check(UpdatedFileHeader);

		UpdatedFileHeader->FileName = PendingRequest.FileName;
		UpdatedFileHeader->DLName = PendingRequest.FileName;
		UpdatedFileHeader->Hash = HashFile(CloudFile->Data.GetData(), CloudFile->Data.Num());
		UpdatedFileHeader->FileSize = FileSize;
	}
	else
	{
		UE_LOG_ONLINE(Warning, TEXT("WriteUserFile request failed. %s"), *McpResult.ErrorMessage.ToString());
	}

	TriggerOnWriteUserFileCompleteDelegates(McpResult.bSucceeded, *PendingRequest.UserId, PendingRequest.FileName);
}

void FOnlineUserCloudMcp::WriteUserFile_HttpRequestProgress(const FHttpRequestPtr HttpRequest, int32 BytesSent, int32 BytesReceived)
{
	const FPendingUserFilePutRequest& PendingOp = UserFilePutRequests.FindChecked(HttpRequest.Get());
	// Just forward this to anyone that is listening
	TriggerOnWriteUserFileProgressDelegates(BytesSent, *PendingOp.UserId, PendingOp.FileName);
}
