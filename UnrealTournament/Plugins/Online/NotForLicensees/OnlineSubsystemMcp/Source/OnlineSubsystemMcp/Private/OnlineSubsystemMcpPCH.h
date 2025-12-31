#pragma once

#include "CoreUObject.h"

#include "Http.h"
#include "Json.h"

#include "IMessageSanitizerInterface.h"

#include "OnlineSubsystem.h"
#include "OnlineSubsystemMcpTypes.h"
#include "OnlineSubsystemMcp.h"

#include "OnlineAccessMcp.h"
#include "OnlineAccountMappingMcp.h"
#include "OnlineBuildInfoServiceMcpV2.h"
#include "OnlineCatalogServiceMcp.h"
#include "OnlineChatMcp.h"
#include "OnlineCodeRedemptionServiceMcp.h"
#include "OnlineConnectionStatusMcp.h"
#include "OnlineEntitlementsMcp.h"
#include "OnlineEulaServiceMcp.h"
#include "OnlineFriendsMcp.h"
#include "OnlineGameAccessMcp.h"
#include "OnlineGroupsMcp.h"
#include "OnlineIdentityMcp.h"
#include "OnlineImageServiceMcp.h"
#include "OnlineMessageMcp.h"
#include "OnlineOrderServiceMcp.h"
#include "OnlinePartyMcp.h"
#include "OnlinePaymentServiceMcp.h"
#include "OnlinePersonaMcp.h"
#include "OnlinePresenceMcp.h"
#include "OnlinePriceEngineServiceMcp.h"
#include "OnlinePurchaseMcp.h"
#include "OnlineServiceAvailabilityMcp.h"
#include "OnlineSessionInterfaceMcp.h"
#include "OnlineStompConnectionManagerMcp.h"
#include "OnlineStoreMcp.h"
#include "OnlineTimeMcp.h"
#include "OnlineTitleFileMcp.h"
#include "OnlineUserCloudMcp.h"
#include "OnlineUsersMcp.h"
#include "OnlineWaitingRoomMcp.h"
#include "OnlineContentControlsServiceMcp.h"

#if WITH_ENGINE
#include "Engine.h"
#include "OnlineSubsystemUtils.h"
#endif

#define INVALID_INDEX -1

/** pre-pended to all OSS logging */
#undef ONLINE_LOG_PREFIX
#define ONLINE_LOG_PREFIX TEXT("MCP: ")
