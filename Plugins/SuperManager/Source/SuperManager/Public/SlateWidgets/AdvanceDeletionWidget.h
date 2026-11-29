// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "AssetRegistry/AssetData.h"
#include "Widgets/SCompoundWidget.h"

class ITableRow;
class STableViewBase;
template <typename ItemType>
class SListView;

class SAdvanceDeletionTab : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAdvanceDeletionTab) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetAssets(TArray<TSharedPtr<FAssetData>> Assets);

private:
	using FAssetListItem = TSharedPtr<FAssetData>;

	TSharedRef<ITableRow> GenerateAssetRow(FAssetListItem AssetItem, const TSharedRef<STableViewBase>& OwnerTable) const;

	TArray<FAssetListItem>				  AssetItems;
	TSharedPtr<SListView<FAssetListItem>> AssetListView;
};
