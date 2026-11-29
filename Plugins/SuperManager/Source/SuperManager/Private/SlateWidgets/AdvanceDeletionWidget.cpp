// Fill out your copyright notice in the Description page of Project Settings.


#include "SlateWidgets/AdvanceDeletionWidget.h"

#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"

#define LOCTEXT_NAMESPACE "SAdvanceDeletionTab"

void SAdvanceDeletionTab::Construct(const FArguments& /*InArgs*/)
{
	FSlateFontInfo TitleTextFont = FCoreStyle::Get().GetWidgetStyle<FTextBlockStyle>(TEXT("EmbossedText")).Font;
	TitleTextFont.Size = 30;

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

		// Second slot for the listing condition dropdown and help text.
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			SNew(SHorizontalBox)
		]

		// Third slot for the asset list and its empty state.
		+ SVerticalBox::Slot()
		.FillHeight(1.f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SAssignNew(AssetListView, SListView<FAssetListItem>)
				.ListItemsSource(&AssetItems)
				.OnGenerateRow(this, &SAdvanceDeletionTab::GenerateAssetRow)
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
		[
			SNew(SHorizontalBox)
		]
	];
}

void SAdvanceDeletionTab::SetAssets(TArray<TSharedPtr<FAssetData>> Assets)
{
	AssetItems = MoveTemp(Assets);
	AssetListView->RequestListRefresh();
}

TSharedRef<ITableRow> SAdvanceDeletionTab::GenerateAssetRow(
	FAssetListItem AssetItem, const TSharedRef<STableViewBase>& OwnerTable) const
{
	return SNew(STableRow<FAssetListItem>, OwnerTable)
	[
		SNew(STextBlock)
		.Text(FText::FromString(AssetItem->GetObjectPathString()))
	];
}

#undef LOCTEXT_NAMESPACE
