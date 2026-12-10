// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "AssetRegistry/AssetData.h"
#include "Types/SlateEnums.h"
#include "Widgets/SCompoundWidget.h"

class ITableRow;
class SButton;
class SCheckBox;
class SRichTextBlock;
class STableViewBase;
class STextBlock;
struct FSlateFontInfo;
enum class ECheckBoxState : uint8;
template <typename ItemType>
class SListView;
template <typename OptionType>
class SComboBox;

class SAdvanceDeletionTab : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SAdvanceDeletionTab) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	void SetAssetsForFolders(TArray<TSharedPtr<FAssetData>> Assets, const TArray<FString>& FolderPaths);

private:
	using FAssetListItem = TSharedPtr<FAssetData>;

	void SetAssets(TArray<FAssetListItem> Assets);

	TSharedRef<ITableRow> GenerateAssetRow(FAssetListItem AssetItem, const TSharedRef<STableViewBase>& OwnerTable);
	void				  OnAssetRowClicked(FAssetListItem AssetItem);

	TSharedRef<SCheckBox> ConstructCheckBox(const FAssetListItem& AssetItem);
	void				  OnCheckBoxStateChanged(ECheckBoxState NewState, FAssetListItem AssetItem);

	TSharedRef<STextBlock> ConstructTextForRowWidget(const FString& TextContent, const FSlateFontInfo& FontToUse);

	TSharedRef<SButton> ConstructButtonForRowWidget(const FAssetListItem& AssetItem);
	FReply				OnDeleteButtonClicked(FAssetListItem ClickedAssetItem);

	TSharedRef<STextBlock> ConstructTextForTabButtons(const FText& TextContent);

	FReply OnSelectAllButtonClicked();
	FReply OnDeselectAllButtonClicked();
	FReply OnDeleteAllButtonClicked();

#pragma region AssetListFilter

	using FAssetFilterOption = TSharedPtr<FText>;

	TSharedRef<SWidget> ConstructAssetFilter();
	void				OnAssetFilterChanged(FAssetFilterOption Option, ESelectInfo::Type SelectInfo);
	void				RefreshFilteredAssetList();

	TArray<FAssetFilterOption>				  AssetFilterOptions;
	FAssetFilterOption						  UnusedAssetsFilterOption;
	FAssetFilterOption						  DuplicateNamesFilterOption;
	FAssetFilterOption						  SelectedAssetFilter;
	TSharedPtr<SComboBox<FAssetFilterOption>> AssetFilterComboBox;
	TArray<FAssetListItem>					  AllAssetItems;
	TSharedPtr<SRichTextBlock> AssetFolderScopeText;

#pragma endregion

	TArray<FAssetListItem>				  AssetItems;
	TSet<FAssetListItem>				  CheckedAssetItems;
	TSharedPtr<SListView<FAssetListItem>> AssetListView;
};
