#pragma once

#include "OnlineUserCloudInterface.h"

typedef TMap<FUniqueNetIdString, TArray<FCloudFileHeader>> FCloudFileHeaderMap;
typedef TMap<FUniqueNetIdString, TArray<FCloudFile>> FCloudFileMap;

class FOnlineUserCloudMcp : public IOnlineUserCloud, public FGameServiceMcp
{
public:
	/**
	* Constructor
	*
	* @param InSubsystem mcp subsystem being used
	*/
	FOnlineUserCloudMcp(FOnlineSubsystemMcp* InSubsystem);

	/**
	* Destructor
	*/
	virtual ~FOnlineUserCloudMcp() override {}

	//~ Begin IOnlineUserCloud interface
	virtual bool GetFileContents(const FUniqueNetId& UserId, const FString& FileName, TArray<uint8>& FileContents) override;
	virtual bool ClearFiles(const FUniqueNetId& UserId) override;
	virtual bool ClearFile(const FUniqueNetId& UserId, const FString& FileName) override;
	virtual void EnumerateUserFiles(const FUniqueNetId& UserId) override;
	virtual void GetUserFileList(const FUniqueNetId& UserId, TArray<FCloudFileHeader>& UserFiles) override;
	virtual bool ReadUserFile(const FUniqueNetId& UserId, const FString& FileName) override;
	virtual bool WriteUserFile(const FUniqueNetId& UserId, const FString& FileName, TArray<uint8>& FileContents) override;
	virtual void CancelWriteUserFile(const FUniqueNetId& UserId, const FString& FileName) override;
	virtual bool DeleteUserFile(const FUniqueNetId& UserId, const FString& FileName, bool bShouldCloudDelete, bool bShouldLocallyDelete) override;
	virtual bool RequestUsageInfo(const FUniqueNetId& UserId) override;
	virtual void DumpCloudState(const FUniqueNetId& UserId) override;
	virtual void DumpCloudFileState(const FUniqueNetId& UserId, const FString& FileName) override;
	//~ End IOnlineUserCloud interface

private:
	FCloudFile* GetCloudFile(const FUniqueNetId& UserId, const FString& FileName, bool bCreateIfMissing = true);
	FCloudFileHeader* GetCloudFileHeader(const FUniqueNetId& UserId, const FString& FileName);
	FString GetLocalFilePath(const FUniqueNetId& UserId, const FString& FileName) const;
	void SaveCloudFileToDisk(const FUniqueNetIdString& UserId, const FString& Filename, const TArray<uint8>& Data) const;
	void SyncLocalCache(const FUniqueNetId& UserId, const TArray<FCloudFileHeader>& InFileHeaders) const;

	void DeleteUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void EnumerateUserFiles_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void ReadUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void RequestUsageInfo_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void WriteUserFile_HttpRequestComplete(FHttpRequestPtr HttpRequest, FHttpResponsePtr HttpResponse, bool bSucceeded);
	void WriteUserFile_HttpRequestProgress(const FHttpRequestPtr HttpRequest, int32 BytesSent, int32 BytesReceived);

private:
	FString EnumerateUserFilesUrl;
	FString UserFileUrl;
	FString WriteUserFileUrl;
	FString RequestUsageInfoUrl;

	bool bCacheFiles;

	FCloudFileHeaderMap FileHeaders;
	FCloudFileMap Files;

	struct FPendingUserRequest
	{
		TSharedPtr<const FUniqueNetIdString> UserId;

		FPendingUserRequest(const FUniqueNetId& InUserId)
			: UserId(MakeShared<FUniqueNetIdString>(InUserId)) {}

		bool operator ==(const FPendingUserRequest& Other) const
		{
			return *UserId == *Other.UserId;
		}
	};

	struct FPendingUserFileRequest : FPendingUserRequest
	{
		FPendingUserFileRequest(const FUniqueNetId& InUserId, const FString& InFileName)
			: FPendingUserRequest(InUserId),
			  FileName(InFileName) {}

		FString FileName;
	};

	struct FPendingUserFilePutRequest : FPendingUserFileRequest
	{
		FPendingUserFilePutRequest(const FUniqueNetId& InUserId, const FString& InFileName, const TSharedRef<FOnlineHttpRequest>& InHttpRequest)
			: FPendingUserFileRequest(InUserId, InFileName),
			  HttpRequest(InHttpRequest) {}

		TSharedRef<FOnlineHttpRequest> HttpRequest;
	};

	TMap<FHttpRequestPtr, FPendingUserRequest> EnumerateUserFilesRequests;
	TMap<FHttpRequestPtr, FPendingUserRequest> RequestUsageInfoRequests;
	TMap<FHttpRequestPtr, FPendingUserFileRequest> UserFileOpRequests;
	TMap<void*, FPendingUserFilePutRequest> UserFilePutRequests;
};
