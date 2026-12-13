// Fill out your copyright notice in the Description page of Project Settings.

#include "AssetActions/QuickMaterialCreationWidget.h"

#include "AssetActions/MaterialGraphBuilder.h"
#include "AssetActions/MaterialTextureParser.h"
#include "AssetRegistry/AssetData.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "Dialog/SCustomDialog.h"
#include "Editor.h"
#include "EditorAssetLibrary.h"
#include "EditorUtilityLibrary.h"
#include "Factories/MaterialFactoryNew.h"
#include "Materials/Material.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Text/STextBlock.h"

#include "DebugHeader.h"

#pragma region SelectionPreview

void UQuickMaterialCreationWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (!IsDesignTime() && !SelectionChangedHandle.IsValid())
	{
		FContentBrowserModule& Browser = FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser");
		SelectionChangedHandle = Browser.GetOnAssetSelectionChanged().AddUObject(this, &UQuickMaterialCreationWidget::OnAssetSelectionChanged);
		UpdateSelectionPreview(UEditorUtilityLibrary::GetSelectedAssetData());
	}
}

void UQuickMaterialCreationWidget::NativeDestruct()
{
	if (FContentBrowserModule* Browser = FModuleManager::GetModulePtr<FContentBrowserModule>("ContentBrowser"))
	{
		Browser->GetOnAssetSelectionChanged().Remove(SelectionChangedHandle);
	}
	SelectionChangedHandle.Reset();
	Super::NativeDestruct();
}

void UQuickMaterialCreationWidget::OnAssetSelectionChanged(const TArray<FAssetData>& SelectedAssets, bool bIsPrimaryBrowser)
{
	if (bIsPrimaryBrowser)
	{
		UpdateSelectionPreview(SelectedAssets);
	}
}

void UQuickMaterialCreationWidget::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	if (SelectionChangedHandle.IsValid())
	{
		UpdateSelectionPreview(UEditorUtilityLibrary::GetSelectedAssetData());
	}
}

FMaterialTexturePatterns UQuickMaterialCreationWidget::GetTexturePatterns() const
{
	return { BaseColorArray, MetallicArray, RoughnessArray, NormalArray, AmbientOcclusionArray, ORMArray };
}

void UQuickMaterialCreationWidget::UpdateSelectionPreview(const TArray<FAssetData>& SelectedAssets)
{
	const FParsedMaterialTextures Parsed = FMaterialTextureParser::Parse(SelectedAssets, GetTexturePatterns(), ChannelPackingType);

	PackingHint = Parsed.PackingHint;
	AutoMaterialName = Parsed.SuggestedName;
	if (AutoMaterialName.IsEmpty() && Parsed.NumMatched > 0)
	{
		AutoMaterialName = TEXT("Use a custom name");
	}
}

#pragma endregion

#pragma region MaterialCreationDialogs

namespace
{
	bool ConfirmSelection(const FParsedMaterialTextures& Parsed)
	{
		// Keep selection previews quiet. Report skipped textures only on Create.
		for (const FString& Message : Parsed.SkippedTextures)
		{
			DebugHelper::PrintLog(Message);
		}

		const FString SkippedMessage = FString::Printf(TEXT("Skipped %d asset(s) that are not Texture2D."), Parsed.NumNonTextures);
		if (!Parsed.NumTextures)
		{
			FString Message = TEXT("Select at least one Texture2D in the Content Browser.");
			if (Parsed.NumNonTextures > 0)
			{
				Message += TEXT("\n") + SkippedMessage;
			}
			DebugHelper::ShowMsgDialog(EAppMsgType::Ok, Message);
			return false;
		}

		if (Parsed.NumNonTextures > 0)
		{
			DebugHelper::ShowNotifyInfo(SkippedMessage);
		}

		if (Parsed.bPackingMismatch)
		{
			const FString Message = Parsed.EffectivePacking == EChannelPackingType::ORM
				? TEXT("None would skip the selected packed texture. Use ORM for this material only?")
				: TEXT("ORM would skip the selected separate masks. Use None for this material only?");
			if (DebugHelper::ShowMsgDialog(EAppMsgType::YesNo, Message + TEXT("\n\nChoose No to cancel.")) != EAppReturnType::Yes)
			{
				return false;
			}
		}

		if (!Parsed.NumMatched)
		{
			DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("No textures match the supported names and channel packing mode."));
			return false;
		}

		if (!Parsed.SkippedTextures.IsEmpty())
		{
			DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Skipped %d texture(s). See the Output Log for details."), Parsed.SkippedTextures.Num()));
		}
		return true;
	}

	bool ConfirmTextureChanges(const FString& Changes)
	{
		// These settings affect every material that uses the source textures.
		return Changes.IsEmpty() || DebugHelper::ShowMsgDialog(EAppMsgType::YesNo, TEXT("Disable sRGB and update compression on these source textures? This affects other materials too.\n") + Changes + TEXT("\n\nChoose No to cancel material creation.")) == EAppReturnType::Yes;
	}
} // namespace

#pragma endregion

#pragma region QuickMaterialCreationCore

void UQuickMaterialCreationWidget::CreateMaterialFromSelectedTextures()
{
	if (bCustomMaterialName && (MaterialName.IsEmpty() || MaterialName.Equals(TEXT("M_"))))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Please enter a valid name."));
		return;
	}

	// Re-read the selection instead of caching the preview.
	const TArray<FAssetData>	  SelectedAssets = UEditorUtilityLibrary::GetSelectedAssetData();
	const FParsedMaterialTextures Parsed = FMaterialTextureParser::Parse(SelectedAssets, GetTexturePatterns(), ChannelPackingType);
	if (!ConfirmSelection(Parsed))
	{
		return;
	}

	const FString& ResolvedMaterialName = bCustomMaterialName ? MaterialName : Parsed.SuggestedName;
	if (ResolvedMaterialName.IsEmpty())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not infer a single material name. Select textures from one set or enable Custom Material Name."));
		return;
	}

	const FString MaterialPath = Parsed.FolderPath / ResolvedMaterialName;
	UMaterial* Material = nullptr;
	if (!ResolveMaterialTarget(MaterialPath, Material))
	{
		return;
	}

	FMaterialTextureSet Textures;
	FString FailedPath;
	if (!FMaterialTextureParser::LoadTextures(Parsed, Textures, FailedPath))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, FString::Printf(TEXT("Could not load texture %s. Material creation cancelled."), *FailedPath));
		return;
	}

	const FMaterialGraphBuilder Builder(Textures);
	if (!ConfirmTextureChanges(Builder.DescribeTextureChanges()))
	{
		return;
	}

	const bool bOverwrite = Material != nullptr;
	if (!bOverwrite)
	{
		Material = Cast<UMaterial>(FAssetToolsModule::GetModule().Get().CreateAsset(
			ResolvedMaterialName, Parsed.FolderPath, UMaterial::StaticClass(), NewObject<UMaterialFactoryNew>()
		));
		if (!Material)
		{
			DebugHelper::ShowMsgDialog(EAppMsgType::Ok, FString::Printf(TEXT("Could not create material at %s."), *MaterialPath));
			return;
		}
	}

	// The material editor works on a preview copy that could overwrite our changes.
	UAssetEditorSubsystem* Editors = GEditor->GetEditorSubsystem<UAssetEditorSubsystem>();
	const bool			   bReopen = bOverwrite && Editors->FindEditorForAsset(Material, false);
	if (bReopen)
	{
		Editors->CloseAllEditorsForAsset(Material);
		if (Editors->FindEditorForAsset(Material, false))
		{
			return;
		}
	}

	const bool bBuilt = Builder.Build(*Material);
	if (bReopen)
	{
		Editors->OpenEditorForAsset(Material);
	}
	if (!bBuilt)
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not build the material graph. See the Output Log for details."));
		return;
	}

	DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("%s material %s"), bOverwrite ? TEXT("Updated") : TEXT("Created"), *MaterialPath));
}

bool UQuickMaterialCreationWidget::ResolveMaterialTarget(const FString& MaterialPath, UMaterial*& OutMaterial) const
{
	OutMaterial = nullptr;
	if (!UEditorAssetLibrary::DoesAssetExist(MaterialPath))
	{
		return true;
	}

	// Never follow a redirector or replace an asset of another type.
	const FAssetData Existing = UEditorAssetLibrary::FindAssetData(MaterialPath);
	if (Existing.AssetClassPath != UMaterial::StaticClass()->GetClassPathName() || Existing.PackageName != FName(*MaterialPath))
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, FString::Printf(TEXT("Only materials can be overwritten. Choose a different name for %s."), *MaterialPath));
		return false;
	}

	const TSharedRef<SCustomDialog> Dialog = SNew(SCustomDialog)
												 .Title(NSLOCTEXT("SuperManager", "OverwriteMaterialTitle", "Overwrite Material?"))
												 .Icon(FAppStyle::GetBrush("Icons.WarningWithColor"))
												 .RootPadding(FMargin(16.f))
												 .Content()
													 [SNew(STextBlock)
														  .WrapTextAt(480.f)
														  .Text(FText::Format(NSLOCTEXT("SuperManager", "OverwriteMaterialMessage", "A material already exists at {0}.\n\nOverwrite replaces all nodes and connections in this material. References to the asset are preserved."), FText::FromString(MaterialPath)))]
												 .Buttons({ SCustomDialog::FButton(NSLOCTEXT("SuperManager", "OverwriteMaterial", "Overwrite")),
															SCustomDialog::FButton(NSLOCTEXT("SuperManager", "CancelOverwrite", "Cancel")).SetButtonRole(SCustomDialog::EButtonRole::Cancel).SetFocus() });
	if (Dialog->ShowModal() != 0)
	{
		return false;
	}

	OutMaterial = Cast<UMaterial>(Existing.GetAsset());
	if (!OutMaterial)
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, FString::Printf(TEXT("Could not load material at %s."), *MaterialPath));
		return false;
	}
	return true;
}

#pragma endregion
