#pragma once

// ----------------------------------------------------------------------------------------------------
// FContentControlsRules

struct FContentControlsRules : FOnlineJsonSerializable
{
	bool Disabled = false;
	bool AllowedToAcquire = true;
	bool AllowedToMakePurchases = true;
	bool CanSeeMatureLanguage = true;
	bool CanAcceptFriendRequest = true;
	bool CanReceiveInGameItems = true;
	bool CanSeeThirdPartyNames = true;
	bool CanDisplayMyUsername = true;
	bool CanSeeOtherPlayersNames = true;
	bool CanUseVoiceChat = true;
	bool CanVoiceChatWithUnknowns = true;
	bool CanUseHousepartyCasting = true;
	bool CanUseFortniteMedia = true;
	FString PlaytimeReportingFrequency = TEXT("none");
	bool PurchaseReportingEnabled = false;
	bool CanUseTextChat = true;
	FString UgcViewing = TEXT("all");
	FString UgcSharing = TEXT("all");

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("disabled", Disabled);
		ONLINE_JSON_SERIALIZE("allowedToAcquire", AllowedToAcquire);
		ONLINE_JSON_SERIALIZE("allowedToMakePurchases", AllowedToMakePurchases);
		ONLINE_JSON_SERIALIZE("canSeeMatureLanguage", CanSeeMatureLanguage);
		ONLINE_JSON_SERIALIZE("canAcceptFriendRequest", CanAcceptFriendRequest);
		ONLINE_JSON_SERIALIZE("canReceiveInGameItems", CanReceiveInGameItems);
		ONLINE_JSON_SERIALIZE("canSeeThirdPartyNames", CanSeeThirdPartyNames);
		ONLINE_JSON_SERIALIZE("canDisplayMyUsername", CanDisplayMyUsername);
		ONLINE_JSON_SERIALIZE("canSeeOtherPlayersNames", CanSeeOtherPlayersNames);
		ONLINE_JSON_SERIALIZE("canUseVoiceChat", CanUseVoiceChat);
		ONLINE_JSON_SERIALIZE("canVoiceChatWithUnknowns", CanVoiceChatWithUnknowns);
		ONLINE_JSON_SERIALIZE("canUseHousepartyCasting", CanUseHousepartyCasting);
		ONLINE_JSON_SERIALIZE("canUseFortniteMedia", CanUseFortniteMedia);
		ONLINE_JSON_SERIALIZE("playtimeReportingFrequency", PlaytimeReportingFrequency);
		ONLINE_JSON_SERIALIZE("purchaseReportingEnabled", PurchaseReportingEnabled);
		ONLINE_JSON_SERIALIZE("canUseTextChat", CanUseTextChat);
		ONLINE_JSON_SERIALIZE("ugcViewing", UgcViewing);
		ONLINE_JSON_SERIALIZE("ugcSharing", UgcSharing);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsRulesSettings

struct FContentControlsRulesSettings : FOnlineJsonSerializable
{
	FContentControlsRules Result;
	FContentControlsRules UserSettings;
	FContentControlsRules NamespaceSettings;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("result", Result);
	ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("namespaceSetting", NamespaceSettings);
	ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("userSetting", UserSettings);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsDownloadRulesResult

struct FContentControlsDownloadRulesResult : FOnlineJsonSerializable
{
	FContentControlsRulesSettings Data;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("data", Data);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsUser

struct FContentControlsUser : FOnlineJsonSerializable
{
	FString PrincipalId;
	int AgeGate;
	bool ContentControlsEnabled;
	bool PinGatedPurchasingEnabled;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE("principalId", PrincipalId);
		ONLINE_JSON_SERIALIZE("ageGate", AgeGate);
		ONLINE_JSON_SERIALIZE("contentControlsEnabled", ContentControlsEnabled);
		ONLINE_JSON_SERIALIZE("pinGatedPurchasingEnabled", PinGatedPurchasingEnabled);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------
// FContentControlsDownloadUserResult

struct FContentControlsDownloadUserResult : FOnlineJsonSerializable
{
	FContentControlsUser Data;

	BEGIN_ONLINE_JSON_SERIALIZER
		ONLINE_JSON_SERIALIZE_OBJECT_SERIALIZABLE("data", Data);
	END_ONLINE_JSON_SERIALIZER
};

// ----------------------------------------------------------------------------------------------------

/**
 * Delegate called when create user process completes
 */
DECLARE_DELEGATE_OneParam(FOnContentControlsServiceCreateUserComplete, const FOnlineError& /*Result*/);

/**
 * Delegate called when download user process completes
 */
DECLARE_DELEGATE_TwoParams(FOnContentControlsServiceDownloadUserComplete, const FOnlineError& /*Result*/, const FContentControlsDownloadUserResult& /*Rules*/);

/**
 * Delegate called when verify user process completes
 */
DECLARE_DELEGATE_OneParam(FOnContentControlsServiceVerifyUserComplete, const FOnlineError& /*Result*/);

/**
 * Delegate called when download rules process completes
 */
DECLARE_DELEGATE_TwoParams(FOnContentControlsServiceDownloadRulesComplete, const FOnlineError& /*Result*/, const FContentControlsDownloadRulesResult& /*Rules*/);

/**
 * Delegate called when update rules process completes
 */
DECLARE_DELEGATE_OneParam(FOnContentControlsServiceUpdateRulesComplete, const FOnlineError& /*Result*/);
