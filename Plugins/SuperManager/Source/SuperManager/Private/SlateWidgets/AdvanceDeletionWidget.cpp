// Fill out your copyright notice in the Description page of Project Settings.


#include "SlateWidgets/AdvanceDeletionWidget.h"

#include "AssetActions/UnusedAssetFilter.h"
#include "DebugHeader.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "SuperManager.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SScrollBar.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/SRichTextBlock.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SAdvanceDeletionTab"

void SAdvanceDeletionTab::Construct(const FArguments& /*InArgs*/)
{
	FSlateFontInfo TitleTextFont = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("EmbossedText")).Font;
	TitleTextFont.Size = 30;

	const FText AssetListHelp = LOCTEXT("AssetListHelp",
		"Filter assets, click a row to locate it in the Content Browser, or check rows for batch deletion.");
	const TSharedRef<SScrollBar> AssetListScrollBar = SNew(SScrollBar)
		.Orientation(Orient_Vertical)
		.AlwaysShowScrollbar(true);

	ChildSlot.Padding(8.f)
	[
		// Main vertical box.
		SNew(SVerticalBox)

		// Title text.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("AdvanceDeletionTitle", "Advance Deletion"))
			.Font(TitleTextFont)
			.Justification(ETextJustify::Center)
			.ColorAndOpacity(FSlateColor(FLinearColor::White))
		]

		// Second slot for the asset filter dropdown and help text.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.f, 0.f, 0.f, 8.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(0.f, 0.f, 12.f, 0.f)
			[
				ConstructAssetFilter()
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.65f)
			.VAlign(VAlign_Center)
			.Padding(0.f, 0.f, 12.f, 0.f)
			[
				SNew(STextBlock)
				.Text(AssetListHelp)
				.ToolTipText(AssetListHelp)
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(0.35f)
			.VAlign(VAlign_Center)
			[
				SAssignNew(AssetFolderScopeText, SRichTextBlock)
				.Text(LOCTEXT("NoAssetFolders", "No folders selected."))
				.DecoratorStyleSet(&FAppStyle::Get())
				.Justification(ETextJustify::Right)
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]
		]

		// Third slot for the asset list and its empty state.
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([this]()
				{
					return AssetItems.IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
				})
				+ SHorizontalBox::Slot()
				.FillWidth(1.f)
				[
					SAssignNew(AssetListView, SListView<FAssetListItem>)
					.ListItemsSource(&AssetItems)
					.OnGenerateRow(this, &SAdvanceDeletionTab::GenerateAssetRow)
					.OnMouseButtonClick(this, &SAdvanceDeletionTab::OnAssetRowClicked)
					.ExternalScrollbar(AssetListScrollBar)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					AssetListScrollBar
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			[
				SNew(STextBlock)
				.Text(LOCTEXT("EmptyAssetList", "No assets to display."))
				.Visibility_Lambda([this]()
				{
					return AssetItems.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed;
				})
			]
		]

		// Fourth slot for the three action buttons.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(0.f, 8.f, 0.f, 0.f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.Padding(0.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.IsEnabled_Lambda([this]() { return CheckedAssetItems.Num() < AssetItems.Num(); })
				.OnClicked(this, &SAdvanceDeletionTab::OnSelectAllButtonClicked)
				[
					ConstructTextForTabButtons(LOCTEXT("SelectAllAssetsButton", "Select All"))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.Padding(4.f, 0.f, 4.f, 0.f)
			[
				SNew(SButton)
				.HAlign(HAlign_Center)
				.IsEnabled_Lambda([this]() { return !CheckedAssetItems.IsEmpty(); })
				.OnClicked(this, &SAdvanceDeletionTab::OnDeselectAllButtonClicked)
				[
					ConstructTextForTabButtons(LOCTEXT("DeselectAllAssetsButton", "Deselect All"))
				]
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.f)
			.Padding(4.f, 0.f, 0.f, 0.f)
			[
				SNew(SButton)
				.ToolTipText(LOCTEXT("DeleteAllAssetsTooltip", "Delete all checked assets."))
				.HAlign(HAlign_Center)
				.IsEnabled_Lambda([this]() { return !CheckedAssetItems.IsEmpty(); })
				.OnClicked(this, &SAdvanceDeletionTab::OnDeleteAllButtonClicked)
				[
					ConstructTextForTabButtons(LOCTEXT("DeleteAllAssetsButton", "Delete All"))
				]
			]
		]
	];
}

void SAdvanceDeletionTab::SetAssetsForFolders(TArray<TSharedPtr<FAssetData>> Assets, const TArray<FString>& FolderPaths)
{
	const FString FolderPathsText = FString::Join(FolderPaths, TEXT(", "));
	FString DisplayFolderPaths = FolderPathsText.ToUpper();
	DisplayFolderPaths.ReplaceInline(TEXT("&"), TEXT("&amp;"));
	DisplayFolderPaths.ReplaceInline(TEXT("<"), TEXT("&lt;"));
	DisplayFolderPaths.ReplaceInline(TEXT(">"), TEXT("&gt;"));

	const FText FolderScopeFormat = LOCTEXT("AssetFolderScope", "Showing assets from {0} and subfolders.");
	const FText EmphasizedFolderPaths = FText::FromString(
		FString::Printf(TEXT("<RichTextBlock.Bold>%s</>"), *DisplayFolderPaths));
	AssetFolderScopeText->SetText(FText::Format(FolderScopeFormat, EmphasizedFolderPaths));
	AssetFolderScopeText->SetToolTipText(FText::Format(FolderScopeFormat, FText::FromString(FolderPathsText)));
	SetAssets(MoveTemp(Assets));
}

void SAdvanceDeletionTab::SetAssets(TArray<FAssetListItem> Assets)
{
	CheckedAssetItems.Reset();
	AllAssetItems = MoveTemp(Assets);
	RefreshFilteredAssetList();
}

#pragma region AssetListFilter

TSharedRef<SWidget> SAdvanceDeletionTab::ConstructAssetFilter()
{
	SelectedAssetFilter = MakeShared<FText>(LOCTEXT("AllAssetsFilter", "All Assets"));
	UnusedAssetsFilterOption = MakeShared<FText>(LOCTEXT("UnusedAssetsFilter", "Unused Assets"));
	DuplicateNamesFilterOption = MakeShared<FText>(LOCTEXT("DuplicateNamesFilter", "Duplicate Names"));
	AssetFilterOptions = {SelectedAssetFilter, UnusedAssetsFilterOption, DuplicateNamesFilterOption};

	return SAssignNew(AssetFilterComboBox, SComboBox<FAssetFilterOption>)
		.OptionsSource(&AssetFilterOptions)
		.InitiallySelectedItem(SelectedAssetFilter)
		.OnGenerateWidget_Lambda([](FAssetFilterOption Option) -> TSharedRef<SWidget>
		{
			return SNew(STextBlock).Text(*Option);
		})
		.OnSelectionChanged(this, &SAdvanceDeletionTab::OnAssetFilterChanged)
		[
			SNew(STextBlock)
			.Text_Lambda([this]() { return *SelectedAssetFilter; })
		];
}

void SAdvanceDeletionTab::OnAssetFilterChanged(FAssetFilterOption Option, ESelectInfo::Type)
{
	if (!Option.IsValid() || Option == SelectedAssetFilter)
	{
		return;
	}

	if (Option == UnusedAssetsFilterOption)
	{
		// Close the dropdown before the redirector fixup opens an editor dialog.
		AssetFilterComboBox->SetIsOpen(false);
		FSuperManagerModule& SuperManagerModule = FModuleManager::GetModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));
		TArray<TSharedPtr<FAssetData>> Assets;
		if (!SuperManagerModule.FixUpAdvanceDeletionRedirectors(Assets))
		{
			AssetFilterComboBox->SetSelectedItem(SelectedAssetFilter);
			return;
		}

		SelectedAssetFilter = Option;
		SetAssets(MoveTemp(Assets));
		return;
	}

	SelectedAssetFilter = Option;
	CheckedAssetItems.Reset();
	RefreshFilteredAssetList();
}

void SAdvanceDeletionTab::RefreshFilteredAssetList()
{
	if (SelectedAssetFilter == UnusedAssetsFilterOption)
	{
		const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
		AssetItems.Reset(AllAssetItems.Num());
		for (const FAssetListItem& AssetItem : AllAssetItems)
		{
			if (SuperManager::IsUnusedAssetCandidate(*AssetItem, AssetRegistry))
			{
				AssetItems.Add(AssetItem);
			}
			else
			{
				CheckedAssetItems.Remove(AssetItem);
			}
		}
	}
	else if (SelectedAssetFilter == DuplicateNamesFilterOption)
	{
		TMap<FName, int32> AssetNameCounts;
		for (const FAssetListItem& AssetItem : AllAssetItems)
		{
			if (!AssetItem->IsRedirector())
			{
				++AssetNameCounts.FindOrAdd(AssetItem->AssetName);
			}
		}

		AssetItems.Reset(AllAssetItems.Num());
		for (const FAssetListItem& AssetItem : AllAssetItems)
		{
			if (!AssetItem->IsRedirector() && AssetNameCounts.FindRef(AssetItem->AssetName) > 1)
			{
				AssetItems.Add(AssetItem);
			}
			else
			{
				CheckedAssetItems.Remove(AssetItem);
			}
		}
	}
	else
	{
		AssetItems = AllAssetItems;
	}
	AssetListView->RequestListRefresh();
}

#pragma endregion

TSharedRef<ITableRow> SAdvanceDeletionTab::GenerateAssetRow(
	FAssetListItem AssetItem, const TSharedRef<STableViewBase>& OwnerTable)
{
	const FSlateFontInfo& RowFont = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("NormalText")).Font;
	const TSharedRef<STextBlock> AssetClassText =
		ConstructTextForRowWidget(AssetItem->AssetClassPath.GetAssetName().ToString(), RowFont);
	AssetClassText->SetOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	AssetClassText->SetToolTipText(AssetClassText->GetText());

	const TSharedRef<STextBlock> AssetPathText =
		ConstructTextForRowWidget(AssetItem->GetObjectPathString(), RowFont);
	AssetPathText->SetClipping(EWidgetClipping::ClipToBounds);

	return SNew(STableRow<FAssetListItem>, OwnerTable)
	.Padding(FMargin(0.f, 2.f))
	[
		SNew(SHorizontalBox)

		// First slot for the asset checkbox.
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.f, 0.f, 6.f, 0.f)
		[
			ConstructCheckBox(AssetItem)
		]

		// Second slot for the asset class name.
		+ SHorizontalBox::Slot()
		.FillWidth(0.25f)
		.VAlign(VAlign_Center)
		.Padding(0.f, 0.f, 8.f, 0.f)
		[
			AssetClassText
		]

		// Third slot for the asset path.
		+ SHorizontalBox::Slot()
		.FillWidth(0.75f)
		.VAlign(VAlign_Center)
		[
			AssetPathText
		]

		// Fourth slot for the asset delete button.
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(8.f, 0.f, 4.f, 0.f)
		[
			ConstructButtonForRowWidget(AssetItem)
		]
	];
}

void SAdvanceDeletionTab::OnAssetRowClicked(FAssetListItem AssetItem)
{
	if (AssetItem.IsValid())
	{
		FSuperManagerModule& SuperManagerModule = FModuleManager::GetModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));
		SuperManagerModule.SyncAssetInContentBrowser(*AssetItem);
	}
}

TSharedRef<STextBlock> SAdvanceDeletionTab::ConstructTextForRowWidget(
	const FString& TextContent, const FSlateFontInfo& FontToUse)
{
	return SNew(STextBlock)
		.Text(FText::FromString(TextContent))
		.Font(FontToUse);
}

TSharedRef<SButton> SAdvanceDeletionTab::ConstructButtonForRowWidget(const FAssetListItem& AssetItem)
{
	return SNew(SButton)
		.Text(LOCTEXT("DeleteAssetButton", "Delete"))
		.OnClicked(this, &SAdvanceDeletionTab::OnDeleteButtonClicked, AssetItem);
}

FReply SAdvanceDeletionTab::OnDeleteButtonClicked(FAssetListItem ClickedAssetItem)
{
	FSuperManagerModule& SuperManagerModule = FModuleManager::GetModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));
	if (SuperManagerModule.DeleteSingleAssetForAssetList(*ClickedAssetItem))
	{
		AllAssetItems.RemoveSingle(ClickedAssetItem);
		CheckedAssetItems.Remove(ClickedAssetItem);
		RefreshFilteredAssetList();
	}
	return FReply::Handled();
}

TSharedRef<STextBlock> SAdvanceDeletionTab::ConstructTextForTabButtons(const FText& TextContent)
{
	return SNew(STextBlock)
		.Text(TextContent)
		.TextStyle(&FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("ButtonText")))
		.Visibility(EVisibility::HitTestInvisible);
}

FReply SAdvanceDeletionTab::OnSelectAllButtonClicked()
{
	for (const FAssetListItem& AssetItem : AssetItems)
	{
		if (!CheckedAssetItems.Contains(AssetItem))
		{
			OnCheckBoxStateChanged(ECheckBoxState::Checked, AssetItem);
		}
	}
	AssetListView->RequestListRefresh();
	return FReply::Handled();
}

FReply SAdvanceDeletionTab::OnDeselectAllButtonClicked()
{
	for (const FAssetListItem& AssetItem : AssetItems)
	{
		if (CheckedAssetItems.Contains(AssetItem))
		{
			OnCheckBoxStateChanged(ECheckBoxState::Unchecked, AssetItem);
		}
	}
	AssetListView->RequestListRefresh();
	return FReply::Handled();
}

FReply SAdvanceDeletionTab::OnDeleteAllButtonClicked()
{
	TArray<FAssetData> AssetsToDelete;
	AssetsToDelete.Reserve(CheckedAssetItems.Num());
	for (const FAssetListItem& AssetItem : AssetItems)
	{
		if (CheckedAssetItems.Contains(AssetItem))
		{
			AssetsToDelete.Add(*AssetItem);
		}
	}

	FSuperManagerModule& SuperManagerModule = FModuleManager::GetModuleChecked<FSuperManagerModule>(TEXT("SuperManager"));
	const TSet<FSoftObjectPath> DeletedAssetPaths = SuperManagerModule.DeleteAssetsForAssetList(AssetsToDelete);
	if (!DeletedAssetPaths.IsEmpty())
	{
		AllAssetItems.RemoveAll([this, &DeletedAssetPaths](const FAssetListItem& AssetItem)
		{
			if (!DeletedAssetPaths.Contains(AssetItem->GetSoftObjectPath()))
			{
				return false;
			}
			CheckedAssetItems.Remove(AssetItem);
			return true;
		});
		RefreshFilteredAssetList();
	}
	return FReply::Handled();
}

TSharedRef<SCheckBox> SAdvanceDeletionTab::ConstructCheckBox(const FAssetListItem& AssetItem)
{
	return SNew(SCheckBox)
		.IsChecked_Lambda([this, AssetItem]()
		{
			return CheckedAssetItems.Contains(AssetItem) ? ECheckBoxState::Checked : ECheckBoxState::Unchecked;
		})
		.OnCheckStateChanged(this, &SAdvanceDeletionTab::OnCheckBoxStateChanged, AssetItem);
}

void SAdvanceDeletionTab::OnCheckBoxStateChanged(ECheckBoxState NewState, FAssetListItem AssetItem)
{
	switch (NewState)
	{
	case ECheckBoxState::Checked:
		CheckedAssetItems.Add(AssetItem);
		DebugHelper::Print(AssetItem->AssetName.ToString() + TEXT(" is checked"), FColor::Green);
		break;

	case ECheckBoxState::Unchecked:
		CheckedAssetItems.Remove(AssetItem);
		DebugHelper::Print(AssetItem->AssetName.ToString() + TEXT(" is unchecked"), FColor::Red);
		break;

	case ECheckBoxState::Undetermined:
		break;
	}
}

#undef LOCTEXT_NAMESPACE
