# OpenMCP

Set of open-source recreations of client-side MCP modules for the Unreal Tournament 2014 (UT4) - these modules were never part of public source code unlike the rest of the game and so it was previously impossible to build the game with full online functionality.

> [!NOTE]
> Even though care was taken to be as compatible with original modules as possible I can't guarantee full ABI compatibility

## Modules

| Component | State |  Notes |
|-----------|-------|--------|
| OnlineSubsystemMcp | Released | Full implementation of services used by UT, other services stubbed out but not yet implemented - see table below |
| GameSubCatalog | Released | Fully implemented |
| GameSubCatalogEditor | Released | Fully implemented |
| ExcelBridgeEditor | Released | Fully implemented |
| LootTables | Released | Fully implemented |
| McpProfileSys | Released | Fully implemented |
| UTMcpProfile | Released | Fully implemented |
| Social | Released | Fully implemented |
| Vivox | Not implemented | Not planned - see note at the end |
| VivoxToken | Not implemented | Not planned - see note at the end |

## OnlineSubsystemMcp
Main online subsystem implementation responsible for interacting with remote services etc.

About half of the services are completely unused by Unreal Tournament and are only stubbed out to keep memory layout and sizes consistent with original binaries.

| Service | Used in UT | Implemented | Notes |
|---------|------------|-------------|-------|
| Game Service | ✅ | ✅ | Generally considered a base-class as "Game service" usually implements game specific API dynamically through `UFUNCTION(ServiceRequest(MCP))` or other sub-services that are server-side modules |
| Online Access  Service | ❌ | ✅ | Used to check for outages through the lightswitch API |
| Account Mapping Service | ✅ | ✅ | Used to query external accounts attached to main epic games account - not directly used by UT, but used internally as part of MCP login procedure |
| Build Info V2 Service | ❌ | ❌ | Used to interact with internal build-info service, used for managing, labeling, promoting etc. builds for EGL (replaces its predecessor that was deprecated late 2014/early 2015) |
| Catalog Service | ❌ | ❌ | Used by EGL for managing game catalog, supports multiple "marketplaces" and was previously used to manage UT and Unreal marketplaces as well |
| Chat Service | ✅ | ✅ | Used by social overlay for its chat feature using XMPP protocol |
| Code Redemption Service | ❌ | ❌ | Used for code redemptions in EGL |
| Connection Status Service | ❌ | ✅ | Can be used to check for internet connection by doing periodical "pings" using HTTP requests - can be enabled through INI configuration |
| Content Controils Service | ✅ | ✅ | Added as part of 2021 EGL only update, backend for this service was never public and this service was quickly deprecated in favor of more versatile EOS parental controls API |
| Entitlements Service | ✅ | ✅ | Used to check whether user is entitled to access a product/item etc. - pretty much anything that was possible to be purchased is an entitlement |
| EULA Service | ❌ | ❌ | Used to query, provide, track and manage in-game EULA consents |
| Friends Service | ✅ | ✅ | Used by social overlay to manage friends list also handles friendslist notifications received through XMPP |
| Game Access Service | ❌ | ❌ | - |
| Group Services | ❌ | ❌ | - |
| Identity Service | ✅ | ✅ | Main account service, handles oauth tokens, sessions, permissions and account data |
| Image Service | ✅ | ✅ | Not used directly by UT but social overlay uses URL of this service to query some images directly |
| Message Service | ❌ | ❌ | - |
| Order Service | ❌ | ❌ | - |
| Party Service | ✅ | ✅ | Used to manage in-game parties through XMPP messaging |
| Payment Service | ❌ | ❌ | - |
| Persona Service | ✅ | ✅ | Was used to find account ids by their display name or email - used by social overlay for its friend request feature |
| Presence Service | ✅ | ✅ | Used to manage users presence "Playing Game X" inside social overlay through XMPP |
| Price Engine Service | ❌ | ❌ | - |
| Purchase Service | ❌ | ❌ | - |
| Service Availability Service | ❌ | ❌ | - |
| Session Service | ✅ | ✅ | Handles matchmaking sessions and their heartbeat - whenever you start a server a matchmaking session is made etc. |
| Stomp Service | ❌ | ❌ | Full purpose unknown, implements the IStompClient which is a client for handling messages through STOMP protocol |
| Store Service | ❌ | ❌ | - |
| Time Service | ❌ | ✅ | Used to query server-side time and date |
| Title File Service | ✅ | ✅ | Used for storing game related files like hotfixes etc. |
| User Cloud Service | ✅ | ✅ | Used for storing per-game user related files such as profiles etc. |
| User Service | ✅ | ✅ | Used to query user related data, offloads bunch of its calls to other services internally such as external ID lookup etc. |
| Waiting Room Service | ❌ | ❌ | Waiting room service uppon game login |

## OnlineGameplayFramework

Set of modules and tools common for any online game made by Epic Games - Handles backend data management, implements common helper libraries etc.

### GameSubCatalog
Module responsible for handling game specific "sub-catalog" and managing in-app purchases though the IOnlinePurchase interface in online subsystem.

### GameSubCatalogEditor
Editor module used for managing the ingame catalog through UAsset files and providing export functionality to backend through json based templates

### LootTables
Editor module used for managing loot tables.

### ExcelBridgeEditor
Editor modules used by LootTables and GameSubCatalogEditor to manage import of data directly from active excel instance through the use of Microsoft.Office.Interop.Excel COM interface or from an excel sheet (interop is implemented in separate C++/CLI wrapper ExcelBridge.dll)

### McpProfileSys
General systems for managing MCP profiles and inventories (based on server side data that are based on the templates generated through GameSubCatalog and LootTables modules)

## Social
Main Social overlay including chat functionality (predecessor of modern day EOS Overlay)

## UTMcpProfile
UT specific implementation of McpProfileSys

## Vivox
Vivox is a third-party library responsible for voice chat functionality inside UT

> [!NOTE]
> Won't be implementing this module... After unity bought Vivox few years back they changed structure of SIP URLs used by Vivox making old libraries fundamentally incompatible with new APIs
> Meanwhile new versions of the Vivox SDK aren't compatible with such old codebase (VC2015) etc. So it's prohibitively large timesink to make this work.
>
> For anyone willing to try "Vivox" module simply implements the `UTVoiceChatFeature` and registers itself as `VoiceChat` modular feature

## VivoxToken
Secondary module to Vivox uses tokengen to generate necessary join and login tokens for use with main Vivox library

> [!NOTE]
> Same reason as Vivox module
>
> For anyone willing to try "VivoxToken" module simply implements the `UTVoiceChatTokenFeature` and registers itself as `VoiceChatToken` modular feature