// Copyright 1998-2016 Epic Games, Inc. All Rights Reserved.

#include "GameSubCatalogEditorPCH.h"
#include "CatalogDefinition.h"
#include "Runtime/JsonUtilities/Public/JsonUtilities.h"
#include "MultiLocHelper.h"

#define LOCTEXT_NAMESPACE "GameSubModule"

static const FString INLINE_FULFILLMENT_PREFIX = TEXT("OfferId:");

UCatalogFulfillment::UCatalogFulfillment()
	: bCrossPromotionEnabled(false)
{
	if (!HasAnyFlags(RF_ClassDefaultObject))
	{
		UniqueId = FGuid::NewGuid().ToString();
	}
}

void UCatalogFulfillment::PostDuplicate(bool bDuplicateForPIE)
{
	Super::PostDuplicate(bDuplicateForPIE);
	UniqueId = FGuid::NewGuid().ToString();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

UCatalogDefinition::UCatalogDefinition(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RefreshIntervalHrs = 24;
	DailyPurchaseHrs = 24;
}

#if WITH_EDITOR

void UCatalogDefinition::GetDisplayAssets(TArray<FString>& Filenames) const
{
	for (const FCatalogOfferSource& Source : Sources)
	{
		for (const FCatalogOfferDefinition& Offer : Source.Offers)
		{
			if (!Offer.DisplayAsset.IsNull())
			{
				Filenames.Add(Offer.DisplayAsset.ToString());
			}
		}
	}
}

void UCatalogDefinition::RegenerateETag()
{
	ETag = FGuid::NewGuid().ToString();
}

void UCatalogDefinition::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	RegenerateETag();

	if (Event.ChangeType == EPropertyChangeType::Duplicate &&
		Event.MemberProperty != nullptr && Event.MemberProperty->GetNameCPP() == TEXT("Sources") &&
		Event.Property != nullptr && Event.Property->GetNameCPP() == TEXT("Offers"))
	{
		TSet<FString> ExistingGuids;
		for (FCatalogOfferSource& Source : Sources)
		{
			for (FCatalogOfferDefinition& CatalogOffer : Source.Offers)
			{
				if (ExistingGuids.Contains(CatalogOffer.OfferId))
				{
					CatalogOffer.OfferId = FGuid::NewGuid().ToString();
				}

				ExistingGuids.Add(CatalogOffer.OfferId);
			}
		}
	}

	Super::PostEditChangeProperty(Event);
	FixupSourceParentLinks();
}
#endif

void UCatalogDefinition::FixupSourceParentLinks()
{
	for (FCatalogOfferSource& Source : Sources)
	{
		Source.Parent = this;
	}
}

void UCatalogDefinition::PostLoad()
{
	Super::PostLoad();

	if (CatalogOffers_DEPRECATED.Num() > 0)
	{
		for (FCatalogOfferDefinition& Offer : CatalogOffers_DEPRECATED)
		{
			if (Offer.Fulfillment_DEPRECATED != nullptr)
			{
				Offer.Fulfillments.AddUnique(Offer.Fulfillment_DEPRECATED);
				Offer.Fulfillment_DEPRECATED = nullptr;
			}

			if (Offer.SinglePurchaseOnly_DEPRECATED)
			{
				for (const auto& Fulfillment : Offer.Fulfillments)
				{
					Offer.DenyFulfillments.Add(Fulfillment);
				}
				Offer.SinglePurchaseOnly_DEPRECATED = false;
			}

			if (Offer.DevName.IsEmpty())
			{
				Offer.DevName = Offer.Title.ToString();
			}
		}

		FCatalogOfferSource Source;
		Source.SourceName = TEXT("Manually Defined");
		Source.Offers = CatalogOffers_DEPRECATED;
		Sources.Add(Source);

		CatalogOffers_DEPRECATED.Empty();
	}

	FixupSourceParentLinks();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

FCatalogOfferSource::FCatalogOfferSource()
	: Parent(nullptr)
{
	ExcelImport.RequiredTables.Add(TEXT("TABLE_EXPORT_CatalogOffers"));

	ExcelImport.OnImportTables.BindLambda([this](const FExcelImportUtil::TableMap& Tables)
	{
		const TSharedRef<FTableRecord>& CatalogOffersTable = Tables.FindChecked(ExcelImport.RequiredTables[0]);
		TArray<const UProperty*> CatalogOffersColumnMap = CatalogOffersTable->MapColumnsToProperties(FCatalogOfferDefinition::StaticStruct(), nullptr);
		int32 OfferIdColumnIdx = INDEX_NONE;
		if (!CatalogOffersTable->ColumnNames.Find(TEXT("OfferId"), OfferIdColumnIdx))
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("CatalogOffers table contains no OfferId column"));
			return false;
		}

		if (Parent)
		{
			Parent->PreEditChange(nullptr);
		}

		TMap<FString, int32> MetaProperties;
		static const FString META_PREFIX = TEXT("META:");
		for (int32 ColIdx = 0; ColIdx < CatalogOffersTable->ColumnNames.Num(); ++ColIdx)
		{
			const FString& ColName = CatalogOffersTable->ColumnNames[ColIdx];
			if (ColName.StartsWith(META_PREFIX))
			{
				FString PropName = ColName.RightChop(META_PREFIX.Len());
				MetaProperties.Add(PropName, ColIdx);
			}
		}

		bool bAllSuccess = true;
		TSet<FString> UpdatedOfferIds;
		for (int i = 0; i < CatalogOffersTable->Rows.Num(); ++i)
		{
			const FString& OfferId = CatalogOffersTable->Rows[i][OfferIdColumnIdx];
			int UpdatingOfferIdx = INDEX_NONE;
			for (int j = 0; j < Offers.Num(); ++j)
			{
				if (Offers[j].OfferId == OfferId)
				{
					UpdatingOfferIdx = j;
					break;
				}
			}

			if (UpdatingOfferIdx == INDEX_NONE)
			{
				FCatalogOfferDefinition TempOffer;
				if (CatalogOffersTable->RowToProperties(i, CatalogOffersColumnMap, &TempOffer))
				{
					UpdatedOfferIds.Add(OfferId);

					Offers.Add(TempOffer);
					UpdatingOfferIdx = Offers.Num() - 1;
				}
				else
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Failed to import new OfferId %s"), *OfferId);
					bAllSuccess = false;
				}
			}
			else
			{
				if (CatalogOffersTable->RowToProperties(i, CatalogOffersColumnMap, &Offers[UpdatingOfferIdx]))
				{
					bool bAlreadyUpdated = false;
					UpdatedOfferIds.Add(OfferId, &bAlreadyUpdated);
					if (bAlreadyUpdated)
					{
						UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Imported OfferId %s more than once!"), *OfferId);
						bAllSuccess = false;
					}
				}
				else
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Failed to import existing OfferId %s"), *OfferId);
					bAllSuccess = false;
				}
			}

			FCatalogOfferDefinition& TheOffer = Offers[UpdatingOfferIdx];
			for (const auto& MetaProp : MetaProperties)
			{
				const FString& Value = CatalogOffersTable->Rows[i][MetaProp.Value];
				bool bFound = false;
				for (int32 j = 0; j < TheOffer.MetaInfo.Num(); ++j)
				{
					FCatalogKeyValue& MetaPair = TheOffer.MetaInfo[j];
					if (MetaPair.Key == MetaProp.Key)
					{
						bFound = true;
						if (Value.IsEmpty())
							TheOffer.MetaInfo.RemoveAtSwap(j);
						else
							MetaPair.Value = Value;
						break;
					}
				}
				if (!bFound && !Value.IsEmpty())
				{
					FCatalogKeyValue NewPair;
					NewPair.Key = MetaProp.Key;
					NewPair.Value = Value;
					TheOffer.MetaInfo.Add(NewPair);
				}
			}
		}

		Offers.RemoveAllSwap([UpdatedOfferIds](const FCatalogOfferDefinition& Item) { return !UpdatedOfferIds.Contains(Item.OfferId); });

		if (Parent)
		{
			Parent->RegenerateETag();
			Parent->PostEditChange();
		}
		return bAllSuccess;
	});
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////

#if WITH_EDITOR

bool FCatalogExporter::ExportCatalog(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const
{
	JsonOut->WriteArrayStart();
	bool bSuccess = ExportCatalog(JsonOut, TEXT("Data.Catalog"), JsonOut, TEXT("Data.Catalog-Loc"), CatalogDefinition, Fulfillments);
	JsonOut->WriteArrayEnd();
	return bSuccess;
}

#define GAME_SUBCATALOG_WRITE_FIELD(OBJ, FIELD_NAME) \
	JsonOut->WriteValue(FJsonObjectConverter::StandardizeCase(TEXT(#FIELD_NAME)), OBJ.FIELD_NAME)
#define GAME_SUBCATALOG_WRITE_FIELD_TEXT(OBJ, FIELD_NAME, CULTURE) \
	JsonOut->WriteValue(FJsonObjectConverter::StandardizeCase(TEXT(#FIELD_NAME)), MultiLocHelper->GetLocalizedString((CULTURE), OBJ.FIELD_NAME))

bool FCatalogExporter::ExportCatalog(const TSharedRef<JsonWriter>& JsonOut, const TCHAR* TemplateId, const TSharedRef<JsonWriter>& LocJsonOut, const TCHAR* LocTemplateId, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const
{
	bool bSuccess = true;

	if (!MultiLocHelper.IsValid() || MultiLocHelper->GetCultures().Num() <= 0)
	{
		UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Unable to properly localize catalog. Try MultiLocHelper->LoadAllArchives()"));
		bSuccess = false;
	}

	for (const FCatalogOfferSource& Source : CatalogDefinition.Sources)
	{
		for (const FCatalogOfferDefinition& Def : Source.Offers)
		{
			if (Def.bEnabledForExport)
			{
				if (!ValidateCatalogOffer(Def, Fulfillments))
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Unable to validate Catalog offer definition %s"), *Def.OfferId);
					bSuccess = false;
				}
			}
		}
	}

	for (const FCatalogTableFilter& Filter : CatalogDefinition.StorefrontFilters)
	{
		if (Filter.Name.IsEmpty())
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog filter matching '%s' has a blank name. This is not allowed."), *Filter.Match);
			bSuccess = false;
		}
		else if (Filter.Match.IsEmpty())
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog filter '%s' matches a blank string. This is not allowed."), *Filter.Name);
			bSuccess = false;
		}
	}

	TMap<FString, FString> ReferencedAppStoreIds[EAppStore::MAX];

	for (const UCatalogFulfillment* FulfillmentPtr : Fulfillments)
	{
		if (FulfillmentPtr != nullptr)
		{
			const UCatalogFulfillment& Fulfillment = *FulfillmentPtr;

			if (Fulfillment.UniqueId.StartsWith(INLINE_FULFILLMENT_PREFIX))
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s uniqueID starts with reserved prefix."), *Fulfillment.GetFullName());
				bSuccess = false;
			}

			if (Fulfillment.ItemGrants.Num() <= 0 && Fulfillment.LootTableAward.IsEmpty() && Fulfillment.EpicOfferGrant.IsEmpty() && Fulfillment.FulfillmentClass.IsEmpty())
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s grants neither items nor a loot table nor an epic offer."), *Fulfillment.GetFullName());
				bSuccess = false;
			}

			for (const FItemQuantity& ItemGrant : Fulfillment.ItemGrants)
			{
				if (ItemGrant.Quantity <= 0)
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s has item grant with invalid quantity %d x %s"), *Fulfillment.GetFullName(), ItemGrant.Quantity, *ItemGrant.TemplateId);
					bSuccess = false;
				}

				if (!IsValidTemplateId(ItemGrant.TemplateId))
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s has item grant with invalid template %d x %s"), *Fulfillment.GetFullName(), ItemGrant.Quantity, *ItemGrant.TemplateId);
					bSuccess = false;
				}
			}

			if (!Fulfillment.LootTableAward.IsEmpty())
			{
				if (!IsValidLootTable(Fulfillment.LootTableAward))
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s has invalid LootTableAward '%s'"), *Fulfillment.GetFullName(), *Fulfillment.LootTableAward);
					bSuccess = false;
				}
			}

			for (int Idx = 0; Idx < EAppStore::MAX; ++Idx)
			{
				const FString& AppStoreId = Fulfillment.AppStoreId[Idx];
				if (!AppStoreId.IsEmpty())
				{
					const FString* OtherFulfillment = ReferencedAppStoreIds[Idx].Find(AppStoreId);
					if (OtherFulfillment != nullptr)
					{
						UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Fulfillment %s references the same AppStoreId as %s: %s %s"), *Fulfillment.GetFullName(), **OtherFulfillment, *EAppStore::ToString((EAppStore::Type)Idx), *AppStoreId);
						UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Do not reuse fulfillments or AppStore offers. Instead generate a new offer/fullfilment. Reusing existing offers may screw up accounting for people who have already purchased."));
						bSuccess = false;
					}
					else
					{
						ReferencedAppStoreIds[Idx].Add(AppStoreId, Fulfillment.UniqueId);
					}
				}
			}
		}
	}

	if (bSuccess)
	{
		JsonOut->WriteObjectStart();
		JsonOut->WriteValue(TEXT("templateId"), TemplateId);
		JsonOut->WriteObjectStart(TEXT("attributes"));
		WriteCatalogToJson(JsonOut, CatalogDefinition, Fulfillments);
		JsonOut->WriteObjectEnd();
		JsonOut->WriteObjectEnd();

		LocJsonOut->WriteObjectStart();
		LocJsonOut->WriteValue(TEXT("templateId"), LocTemplateId);
		LocJsonOut->WriteObjectStart(TEXT("attributes"));
		WriteCatalogLocToJson(LocJsonOut, CatalogDefinition, Fulfillments);
		LocJsonOut->WriteObjectEnd();
		LocJsonOut->WriteObjectEnd();
	}

	return bSuccess;
}

void FCatalogExporter::WriteCatalogLocToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const
{
	JsonOut->WriteArrayStart(TEXT("localization"));
	for (const FString& CultureCode : MultiLocHelper->GetCultures())
	{
		JsonOut->WriteObjectStart();
		{
			JsonOut->WriteValue(TEXT("culture"), CultureCode);
			JsonOut->WriteObjectStart(TEXT("offers"));
			for (const FCatalogOfferSource& Source : CatalogDefinition.Sources)
			{
				for (const FCatalogOfferDefinition& CatalogOffer : Source.Offers)
				{
					if (CatalogOffer.bEnabledForExport)
					{
						WriteCatalogOfferLocalizationToJson(JsonOut, CultureCode, CatalogOffer);
					}
				}
			}
			JsonOut->WriteObjectEnd();
		}
		JsonOut->WriteObjectEnd();
	}
	JsonOut->WriteArrayEnd();
}

static bool IsCatalogItemPriceValid(const FCatalogItemPrice& Price)
{
	if (Price.RegularPrice >= 0)
	{
		return true;
	}

	for (const FCatalogItemSalePrice& SalePrice : Price.SalePrices)
	{
		if (SalePrice.SalePrice >= 0)
		{
			return true;
		}
	}

	return false;
}

bool FCatalogExporter::ValidateCatalogOffer(const FCatalogOfferDefinition& CatalogOffer, const TArray<const UCatalogFulfillment*>& Fulfillments) const
{
	if (!CatalogOffer.bEnabledForExport)
	{
		UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s is not enabled for export"), *CatalogOffer.GetName());
		return false;
	}
	bool bSuccess = true;

	if (CatalogOffer.FilterWeight < 0)
	{
		UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has invalid filter weight %f"), *CatalogOffer.GetName(), CatalogOffer.FilterWeight);
		bSuccess = false;
	}

	if (CatalogOffer.MatchFilter.IsEmpty())
	{
		UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Enabled catalog offer %s must specify a match filter to be mapped to a storefront."), *CatalogOffer.GetName());
		bSuccess = false;
	}

	using CurrencyTypesTuple_t = TTuple<EStoreCurrencyType::Type /*CurrencyType*/, const FString* /*CurrencySubType*/>;

	TArray<CurrencyTypesTuple_t> UniquePriceList;
	UniquePriceList.Reserve(CatalogOffer.Prices.Num());

	for (const FCatalogItemPrice& Price : CatalogOffer.Prices)
	{
		CurrencyTypesTuple_t CurrencyPair = MakeTuple(Price.CurrencyType.GetValue(), &Price.CurrencySubType);
		const bool bCurrencyPairAlreadyExists = UniquePriceList.ContainsByPredicate(
			[&CurrencyPair](const CurrencyTypesTuple_t& ExistingTuple)
			{
				return CurrencyPair.Get<0>() == ExistingTuple.Get<0>()
					&& *CurrencyPair.Get<1>() == *ExistingTuple.Get<1>();
			});
		if (bCurrencyPairAlreadyExists)
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has multiple prices for the same currency '%s' and currency sub-type '%s'"), *CatalogOffer.GetName(), *EStoreCurrencyType::ToString(Price.CurrencyType), *Price.CurrencySubType);
			bSuccess = false;
		}
		else
		{
			UniquePriceList.Add(MoveTemp(CurrencyPair));
		}

		if (!IsCatalogItemPriceValid(Price))
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has a %s price which is < 0 and no sales to ever make it purchasable"), *CatalogOffer.GetName(), *EStoreCurrencyType::ToString(Price.CurrencyType));
			bSuccess = false;
		}

		switch (Price.CurrencyType)
		{
		case EStoreCurrencyType::RealMoney:
			break;
		case EStoreCurrencyType::MtxCurrency:
			if (!Price.CurrencySubType.IsEmpty())
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has a %s price with a currency sub-type defined (should be empty)"), *CatalogOffer.GetName(), *EStoreCurrencyType::ToString(Price.CurrencyType));
				bSuccess = false;
			}
			break;
		case EStoreCurrencyType::Other:
			break;
		case EStoreCurrencyType::GameItem:
			if (Price.CurrencySubType.IsEmpty())
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has a GameItem price with no currency sub-type defined (should be an item TemplateID)"), *CatalogOffer.GetName());
				bSuccess = false;
			}
			if (!IsValidTemplateId(Price.CurrencySubType))
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has a GameItem price referencing invalid TemplateId %s"), *CatalogOffer.GetName(), *Price.CurrencySubType);
				bSuccess = false;
			}
			break;
		default:
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Unhandled Price EStoreCurrencyType"));
			bSuccess = false;
		}

		TArray<FCatalogItemSalePrice> SortedPrices = Price.SalePrices;
		SortedPrices.Sort([](const FCatalogItemSalePrice& PriceA, const FCatalogItemSalePrice& PriceB)
		{
			return PriceA.StartTime < PriceB.StartTime;
		});

		const FCatalogItemSalePrice* PreviousSaleItem = nullptr;

		for (const FCatalogItemSalePrice& SaleItem : SortedPrices)
		{
			if (SaleItem.SalePrice < 0)
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a sale price for %s which is < 0"), *CatalogOffer.OfferId, *EStoreCurrencyType::ToString(Price.CurrencyType));
				bSuccess = false;
			}

			if (SaleItem.SalePrice > Price.RegularPrice && SaleItem.SaleType != ECatalogSaleType::UndecoratedNewPrice)
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a sale price for %s which is higher than the regular price"), *CatalogOffer.OfferId, *EStoreCurrencyType::ToString(Price.CurrencyType));
				bSuccess = false;
			}

			switch (SaleItem.SaleType)
			{
			case ECatalogSaleType::NotOnSale:
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a %s sale price with an unset SaleType"), *CatalogOffer.OfferId, *ECatalogSaleType::ToString(SaleItem.SaleType));
				bSuccess = false;
				break;
			case ECatalogSaleType::UndecoratedNewPrice:
			case ECatalogSaleType::AmountOff:
			case ECatalogSaleType::PercentOff:
			case ECatalogSaleType::PercentOn:
			case ECatalogSaleType::Strikethrough:
				break;
			default:
				checkf(false, TEXT("Unhandled SaleType"));
			}

			if (SaleItem.StartTime == SaleItem.EndTime)
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a %s sale price with a Start Time the same as End time (%s)"), *CatalogOffer.OfferId, *ECatalogSaleType::ToString(SaleItem.SaleType), *SaleItem.StartTime.ToString());
				bSuccess = false;
			}
			else if (SaleItem.StartTime > SaleItem.EndTime)
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a %s sale price with a Start Time (%s) after the End time (%s)"), *CatalogOffer.OfferId, *ECatalogSaleType::ToString(SaleItem.SaleType), *SaleItem.StartTime.ToString(), *SaleItem.EndTime.ToString());
				bSuccess = false;
			}

			if (PreviousSaleItem != nullptr && PreviousSaleItem->EndTime >= SaleItem.StartTime)
			{
				UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog sale offer %s has a %s sale price with from (%s->%s) that overlaps another sale (%s->%s).  Sale periods must not overlap."), *CatalogOffer.OfferId, *ECatalogSaleType::ToString(SaleItem.SaleType), *SaleItem.StartTime.ToString(), *SaleItem.EndTime.ToString(), *PreviousSaleItem->StartTime.ToString(), *PreviousSaleItem->EndTime.ToString());
				bSuccess = false;
			}

			PreviousSaleItem = &SaleItem;
		}
	}

	for (const UCatalogFulfillment* Fulfillment : CatalogOffer.RequiredFulfillments)
	{
		if (Fulfillment != nullptr && !Fulfillments.Contains(Fulfillment))
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s references Required Fulfillment %s which is not included in the exported fulfillments list"), *CatalogOffer.GetName(), *Fulfillment->GetFullName());
			bSuccess = false;
		}
	}

	for (const UCatalogFulfillment* Fulfillment : CatalogOffer.DenyFulfillments)
	{
		if (Fulfillment != nullptr && !Fulfillments.Contains(Fulfillment))
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s references Deny Fulfillment %s which is not included in the exported fulfillments list"), *CatalogOffer.GetName(), *Fulfillment->GetFullName());
			bSuccess = false;
		}
	}

	bool bIsRealMoney = false;
	for (const auto& AppStoreId : CatalogOffer.AppStoreId)
	{
		if (!AppStoreId.IsEmpty())
		{
			bIsRealMoney = true;
			break;
		}
	}
	if (bIsRealMoney)
	{
		if (CatalogOffer.InlineFulfillment.Num() > 0)
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("RealMoney Catalog offer %s cannot have inline fulfillments"), *CatalogOffer.GetName());
			bSuccess = false;
		}
	}
	else
	{
		bool bRefValid = false;
		for (const UCatalogFulfillment* Fulfillment : CatalogOffer.Fulfillments)
		{
			if (Fulfillment != nullptr)
			{
				bRefValid = true;

				if (!Fulfillments.Contains(Fulfillment))
				{
					UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s references Fulfillment %s which is not included in the exported fulfillments list"), *CatalogOffer.GetName(), *Fulfillment->GetFullName());
					bSuccess = false;
				}
			}
		}
		if (!bRefValid && CatalogOffer.InlineFulfillment.Num() <= 0)
		{
			UE_LOG(LogGameSubCatalogEditor, Error, TEXT("Catalog offer %s has no fulfillment package defined"), *CatalogOffer.GetName());
			bSuccess = false;
		}
	}

	return bSuccess;
}

static void WritePriceToJson(const TSharedRef<FCatalogExporter::JsonWriter>& JsonOut, const FCatalogItemPrice& Price)
{
	JsonOut->WriteObjectStart();
	{
		JsonOut->WriteValue(TEXT("currencyType"), EStoreCurrencyType::ToString(Price.CurrencyType));
		GAME_SUBCATALOG_WRITE_FIELD(Price, CurrencySubType);
		GAME_SUBCATALOG_WRITE_FIELD(Price, RegularPrice);

		JsonOut->WriteArrayStart(TEXT("saleItems"));
		{
			for (const FCatalogItemSalePrice& SaleItem : Price.SalePrices)
			{
				JsonOut->WriteObjectStart();
				{
					GAME_SUBCATALOG_WRITE_FIELD(SaleItem, SalePrice);
					JsonOut->WriteValue(TEXT("saleType"), ECatalogSaleType::ToString(SaleItem.SaleType));
					JsonOut->WriteValue(TEXT("startTime"), *SaleItem.StartTime.ToIso8601());
					JsonOut->WriteValue(TEXT("endTime"), *SaleItem.EndTime.ToIso8601());
				}
				JsonOut->WriteObjectEnd();
			}
		}
		JsonOut->WriteArrayEnd();
	}
	JsonOut->WriteObjectEnd();
}

void FCatalogExporter::WriteCommonOfferFields(const TSharedRef<JsonWriter>& JsonOut, const FCatalogOfferDefinition& CatalogOffer) const
{
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, OfferId);
	JsonOut->WriteArrayStart(TEXT("prices"));
	for (const FCatalogItemPrice& Price : CatalogOffer.Prices)
	{
		WritePriceToJson(JsonOut, Price);
	}
	if (CatalogOffer.Prices.Num() <= 0 && CatalogOffer.IsRealMoneyOffer())
	{
		FCatalogItemPrice Price(0, EStoreCurrencyType::RealMoney, FString());
		WritePriceToJson(JsonOut, Price);
	}
	JsonOut->WriteArrayEnd();
	JsonOut->WriteArrayStart(TEXT("categories"));
	for (const FString& Category : CatalogOffer.Categories)
	{
		JsonOut->WriteValue(Category);
	}
	JsonOut->WriteArrayEnd();
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, DailyLimit);
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, WeeklyLimit);
	JsonOut->WriteArrayStart(TEXT("requiredFulfillmentIds"));
	for (const UCatalogFulfillment* Fulfillment : CatalogOffer.RequiredFulfillments)
	{
		if (Fulfillment != nullptr)
		{
			JsonOut->WriteValue(Fulfillment->UniqueId);
		}
	}
	JsonOut->WriteArrayEnd();
	JsonOut->WriteArrayStart(TEXT("denyFulfillmentIds"));
	for (const UCatalogFulfillment* Fulfillment : CatalogOffer.DenyFulfillments)
	{
		if (Fulfillment != nullptr)
		{
			JsonOut->WriteValue(Fulfillment->UniqueId);
		}
	}
	JsonOut->WriteArrayEnd();
	JsonOut->WriteArrayStart(TEXT("appStoreId"));
	for (int i = 0; i < EAppStore::MAX; ++i)
	{
		JsonOut->WriteValue(CatalogOffer.AppStoreId[i]);
	}
	JsonOut->WriteArrayEnd();
}

void FCatalogExporter::WriteCatalogOfferToJson(const TSharedRef<JsonWriter>& JsonOut, const FCatalogOfferDefinition& CatalogOffer) const
{
	check(CatalogOffer.bEnabledForExport);

	WriteCommonOfferFields(JsonOut, CatalogOffer);
	JsonOut->WriteArrayStart(TEXT("fulfillmentIds"));
	for (const UCatalogFulfillment* Fulfillment : CatalogOffer.Fulfillments)
	{
		if (Fulfillment != nullptr)
		{
			JsonOut->WriteValue(Fulfillment->UniqueId);
		}
	}
	if (CatalogOffer.InlineFulfillment.Num() > 0)
	{
		JsonOut->WriteValue(INLINE_FULFILLMENT_PREFIX + CatalogOffer.OfferId);
	}
	JsonOut->WriteArrayEnd();
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, DevName);
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, MatchFilter);
	GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, FilterWeight);
	JsonOut->WriteObjectStart(TEXT("meta"));
	for (const FCatalogKeyValue& Pair : CatalogOffer.MetaInfo)
	{
		JsonOut->WriteValue(Pair.Key, Pair.Value);
	}
	for (const FCatalogKeyValue& Pair : CatalogOffer.ServerMetaInfo)
	{
		JsonOut->WriteValue(Pair.Key, Pair.Value);
	}
	JsonOut->WriteObjectEnd();
}

static void WriteItemGrant(const TSharedRef<FCatalogExporter::JsonWriter>& JsonOut, const FItemQuantity& Item)
{
	JsonOut->WriteObjectStart();
	JsonOut->WriteValue(TEXT("templateId"), Item.TemplateId);
	JsonOut->WriteValue(TEXT("quantity"), Item.Quantity);
	if (Item.Attributes.JsonObject.IsValid())
	{
		JsonOut->WriteIdentifierPrefix(TEXT("attributes"));
		FJsonSerializer::Serialize(Item.Attributes.JsonObject.ToSharedRef(), JsonOut, false);
	}
	JsonOut->WriteObjectEnd();
}

void FCatalogExporter::WriteCatalogOfferLocalizationToJson(const TSharedRef<JsonWriter>& JsonOut, const FString& CultureCode, const FCatalogOfferDefinition& CatalogOffer) const
{
	check(CatalogOffer.bEnabledForExport);

	const UStruct* MetaStructType = nullptr;
	const void* MetaStructPtr = nullptr;
	if (CatalogOffer.MetaAsset)
	{
		CatalogOffer.MetaAsset->GetExportStruct(MetaStructType, MetaStructPtr);
	}

	JsonOut->WriteObjectStart(CatalogOffer.OfferId);
	{
		WriteCommonOfferFields(JsonOut, CatalogOffer);
		JsonOut->WriteArrayStart(TEXT("metaInfo"));
		for (const FCatalogKeyValue& Pair : CatalogOffer.MetaInfo)
		{
			JsonOut->WriteObjectStart();
			GAME_SUBCATALOG_WRITE_FIELD(Pair, Key);
			GAME_SUBCATALOG_WRITE_FIELD(Pair, Value);
			JsonOut->WriteObjectEnd();
		}
		JsonOut->WriteArrayEnd();
		if (MetaStructType != nullptr && MetaStructPtr != nullptr)
		{
			JsonOut->WriteObjectStart(TEXT("metaAssetInfo"));
			JsonOut->WriteValue(TEXT("structName"), MetaStructType->GetName());
			FString OutJson;
			if (FJsonObjectConverter::UStructToJsonObjectString(MetaStructType, MetaStructPtr, OutJson, 0, 0, JsonOut->GetIndentLevel()))
			{
				JsonOut->WriteRawJSONValue(TEXT("payload"), OutJson);
			}
			JsonOut->WriteObjectEnd();
		}
		GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, CatalogGroup);
		GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, CatalogGroupPriority);
		GAME_SUBCATALOG_WRITE_FIELD(CatalogOffer, SortPriority);
		GAME_SUBCATALOG_WRITE_FIELD_TEXT(CatalogOffer, Title, CultureCode);
		GAME_SUBCATALOG_WRITE_FIELD_TEXT(CatalogOffer, ShortDescription, CultureCode);
		GAME_SUBCATALOG_WRITE_FIELD_TEXT(CatalogOffer, Description, CultureCode);
		JsonOut->WriteValue(TEXT("displayAssetPath"), !CatalogOffer.DisplayAsset.IsNull() ? CatalogOffer.DisplayAsset.ToString() : FString());

		JsonOut->WriteArrayStart(TEXT("itemGrants"));
		for (const FItemQuantity& Item : CatalogOffer.InlineFulfillment)
		{
			WriteItemGrant(JsonOut, Item);
		}
		for (const UCatalogFulfillment* Fulfillment : CatalogOffer.Fulfillments)
		{
			if (Fulfillment)
			{
				for (const FItemQuantity& Item : Fulfillment->ItemGrants)
				{
					WriteItemGrant(JsonOut, Item);
				}
			}
		}
		JsonOut->WriteArrayEnd();
	}
	JsonOut->WriteObjectEnd();
}

void FCatalogExporter::WriteFulfillmentToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogFulfillment& Fulfillment, const FString& DevName) const
{
	GAME_SUBCATALOG_WRITE_FIELD(Fulfillment, UniqueId);

	JsonOut->WriteValue(TEXT("devName"), DevName);
	JsonOut->WriteValue(TEXT("crossPromotionEnabled"), Fulfillment.bCrossPromotionEnabled);
	if (!Fulfillment.FulfillmentClass.IsEmpty())
	{
		JsonOut->WriteValue(TEXT("$className"), Fulfillment.FulfillmentClass);
	}

	JsonOut->WriteObjectStart(TEXT("meta"));
	for (const FCatalogKeyValue& Pair : Fulfillment.MetaInfo)
	{
		JsonOut->WriteValue(Pair.Key, Pair.Value);
	}
	JsonOut->WriteObjectEnd();

	JsonOut->WriteArrayStart(TEXT("itemGrants"));
	for (const FItemQuantity& ItemGrant : Fulfillment.ItemGrants)
	{
		WriteItemGrant(JsonOut, ItemGrant);
	}
	JsonOut->WriteArrayEnd();

	GAME_SUBCATALOG_WRITE_FIELD(Fulfillment, LootTableAward);
	GAME_SUBCATALOG_WRITE_FIELD(Fulfillment, EpicOfferGrant);

	JsonOut->WriteArrayStart(TEXT("appStoreId"));
	for (int i = 0; i < EAppStore::MAX; ++i)
	{
		JsonOut->WriteValue(Fulfillment.AppStoreId[i]);
	}
	JsonOut->WriteArrayEnd();
}

void FCatalogExporter::WriteCatalogToJson(const TSharedRef<JsonWriter>& JsonOut, const UCatalogDefinition& CatalogDefinition, const TArray<const UCatalogFulfillment*>& Fulfillments) const
{
	JsonOut->WriteValue(TEXT("etag"), CatalogDefinition.ETag);
	JsonOut->WriteValue(TEXT("refreshIntervalHrs"), CatalogDefinition.RefreshIntervalHrs);
	JsonOut->WriteValue(TEXT("dailyPurchaseHrs"), CatalogDefinition.DailyPurchaseHrs);

	JsonOut->WriteArrayStart(TEXT("cultures"));
	for (const FString& CultureCode : MultiLocHelper->GetCultures())
	{
		JsonOut->WriteValue(CultureCode);
	}
	JsonOut->WriteArrayEnd();

	JsonOut->WriteArrayStart(TEXT("catalogOffers"));
	for (const FCatalogOfferSource& Source : CatalogDefinition.Sources)
	{
		for (const FCatalogOfferDefinition& CatalogOffer : Source.Offers)
		{
			if (CatalogOffer.bEnabledForExport)
			{
				JsonOut->WriteObjectStart();
				WriteCatalogOfferToJson(JsonOut, CatalogOffer);
				JsonOut->WriteObjectEnd();
			}
		}
	}
	JsonOut->WriteArrayEnd();

	JsonOut->WriteArrayStart(TEXT("fulfillments"));
	for (const UCatalogFulfillment* Fulfillment : Fulfillments)
	{
		JsonOut->WriteObjectStart();
		WriteFulfillmentToJson(JsonOut, *Fulfillment, Fulfillment->GetName());
		JsonOut->WriteObjectEnd();
	}
	for (const FCatalogOfferSource& Source : CatalogDefinition.Sources)
	{
		for (const FCatalogOfferDefinition& CatalogOffer : Source.Offers)
		{
			if (CatalogOffer.bEnabledForExport && CatalogOffer.InlineFulfillment.Num() > 0)
			{
				UCatalogFulfillment* Fulfillment = NewObject<UCatalogFulfillment>();
				Fulfillment->UniqueId = INLINE_FULFILLMENT_PREFIX + CatalogOffer.OfferId;
				Fulfillment->bCrossPromotionEnabled = false;
				Fulfillment->ItemGrants = CatalogOffer.InlineFulfillment;

				JsonOut->WriteObjectStart();
				WriteFulfillmentToJson(JsonOut, *Fulfillment, CatalogOffer.DevName);
				JsonOut->WriteValue(TEXT("isEphemeral"), true);
				JsonOut->WriteObjectEnd();
			}
		}
	}
	JsonOut->WriteArrayEnd();

	WriteStorefrontFilters(JsonOut, CatalogDefinition.StorefrontFilters);
}

void FCatalogExporter::WriteStorefrontFilters(const TSharedRef<JsonWriter>& JsonOut, const TArray<FCatalogTableFilter>& StoreFrontFilters) const
{
	TMap<FString, TArray<FCatalogTableFilter>> FilterGroups;
	for (const FCatalogTableFilter& Filter : StoreFrontFilters)
	{
		FilterGroups.FindOrAdd(Filter.Name).Add(Filter);
	}

	JsonOut->WriteObjectStart(TEXT("storefronts"));
	for (const auto& It : FilterGroups)
	{
		JsonOut->WriteArrayStart(It.Key);
		for (const FCatalogTableFilter& Filter : It.Value)
		{
			JsonOut->WriteObjectStart();
			JsonOut->WriteValue(TEXT("match"), Filter.Match);
			JsonOut->WriteValue(TEXT("pullCount"), Filter.PullCount);
			JsonOut->WriteObjectEnd();
		}
		JsonOut->WriteArrayEnd();
	}
	JsonOut->WriteObjectEnd();
}

#endif

#undef LOCTEXT_NAMESPACE
