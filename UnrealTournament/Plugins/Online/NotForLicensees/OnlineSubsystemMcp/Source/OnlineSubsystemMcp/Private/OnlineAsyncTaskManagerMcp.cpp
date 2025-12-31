#include "OnlineSubsystemMcpPCH.h"
#include "OnlineAsyncTaskManagerMcp.h"

void FOnlineAsyncTaskManagerMcp::OnlineTick()
{
	check(Subsystem);
	check(FPlatformTLS::GetCurrentThreadId() == OnlineThreadId || !FPlatformProcess::SupportsMultithreading());
}
