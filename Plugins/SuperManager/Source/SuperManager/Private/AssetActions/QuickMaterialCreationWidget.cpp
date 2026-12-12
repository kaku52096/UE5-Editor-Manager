// Fill out your copyright notice in the Description page of Project Settings.

#include "AssetActions/QuickMaterialCreationWidget.h"

#include "AssetRegistry/AssetData.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "Dialog/SCustomDialog.h"
#include "Editor.h"
#include "EditorAssetLibrary.h"
#include "EditorUtilityLibrary.h"
#include "Engine/Texture2D.h"
#include "Factories/MaterialFactoryNew.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "Widgets/Text/STextBlock.h"

#include "DebugHeader.h"

#pragma region ChannelPacking

namespace
{
	struct FChannelConnection
	{
		const TCHAR*	  Output;
		EMaterialProperty Input;
	};

	// One matched texture creates one sample, even when several inputs use it.
	struct FMaterialTextureRule
	{
		const TArray<FString>&				  Patterns;
		TOptional<TextureCompressionSettings> Compression;
		TArray<FChannelConnection>			  Connections;
		TOptional<EChannelPackingType>		  Packing;
		UTexture2D*							  Texture = nullptr;
		TOptional<FString>					  MaterialStem;

		bool NeedsTextureUpdate() const
		{
			return Texture && Compression.IsSet()
				&& (Texture->SRGB || Texture->CompressionSettings != Compression.GetValue());
		}
	};

	// Base color and normal work in either mode. An empty output selects RGB.
	TArray<FMaterialTextureRule> MakeTextureRules(const UQuickMaterialCreationWidget& Widget)
	{
		return {
			{ Widget.BaseColorArray, {}, { { TEXT(""), MP_BaseColor } }, {} },
			{ Widget.MetallicArray, TC_Masks, { { TEXT("R"), MP_Metallic } }, EChannelPackingType::None },
			{ Widget.RoughnessArray, TC_Masks, { { TEXT("R"), MP_Roughness } }, EChannelPackingType::None },
			{ Widget.NormalArray, TC_Normalmap, { { TEXT(""), MP_Normal } }, {} },
			{ Widget.AmbientOcclusionArray, TC_Masks, { { TEXT("R"), MP_AmbientOcclusion } }, EChannelPackingType::None },
			{ Widget.ORMArray, TC_Masks, { { TEXT("R"), MP_AmbientOcclusion }, { TEXT("G"), MP_Roughness }, { TEXT("B"), MP_Metallic } }, EChannelPackingType::ORM }
		};
	}

	// Cut at the matched usage, keeping variants like "02_red" but dropping "_nor_gl_2k".
	FString ExtractMaterialStem(const FString& TextureName, int32 UsageIndex)
	{
		if (TextureName.StartsWith(TEXT("T_")) && UsageIndex <= 2)
		{
			return FString();
		}
		FString Stem = TextureName.Left(UsageIndex);
		Stem.RemoveFromStart(TEXT("T_"));
		Stem.RemoveFromEnd(TEXT("_"));

		// Some exporters put the resolution before the usage, e.g. T_Brick_4K_ORM.
		int32 Separator;
		if (Stem.EndsWith(TEXT("K")) && Stem.FindLastChar(TEXT('_'), Separator))
		{
			const FString Size = Stem.Mid(Separator + 1, Stem.Len() - Separator - 2);
			if (!Size.IsEmpty() && Size.IsNumeric())
			{
				Stem.LeftInline(Separator);
			}
		}
		return Stem;
	}

	FMaterialTextureRule* MatchTexture(const FString& Name, TArray<FMaterialTextureRule>& Rules)
	{
		// Prefer the last usage token, e.g. T_Metal_Plate_ORM_2K. Ignore empty user entries.
		FMaterialTextureRule* Match = nullptr;
		int32				  BestIndex = INDEX_NONE;
		for (FMaterialTextureRule& Rule : Rules)
		{
			for (const FString& Pattern : Rule.Patterns)
			{
				if (Pattern.IsEmpty())
				{
					continue;
				}

				const int32 Index = Name.Find(Pattern, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
				const int32 End = Index + Pattern.Len();
				if (Index > BestIndex && (End == Name.Len() || Name[End] == TEXT('_')))
				{
					BestIndex = Index;
					Match = &Rule;
				}
			}
		}
		if (Match)
		{
			// Two sets may compete for the same input. An empty stem marks ambiguity.
			const FString Stem = ExtractMaterialStem(Name, BestIndex);
			if (!Match->MaterialStem.IsSet())
			{
				Match->MaterialStem = Stem;
			}
			else if (!Match->MaterialStem->Equals(Stem, ESearchCase::IgnoreCase))
			{
				Match->MaterialStem->Reset();
			}
		}
		return Match;
	}

	FString GetAutoMaterialName(const TArray<FMaterialTextureRule>& Rules, EChannelPackingType Effective)
	{
		FString Stem;
		for (const FMaterialTextureRule& Rule : Rules)
		{
			if (!Rule.MaterialStem.IsSet() || (Rule.Packing.IsSet() && Rule.Packing.GetValue() != Effective))
			{
				continue;
			}

			// Never choose an overwrite target arbitrarily from unrelated texture sets.
			const FString& Candidate = Rule.MaterialStem.GetValue();
			if (Candidate.IsEmpty() || (!Stem.IsEmpty() && !Stem.Equals(Candidate, ESearchCase::IgnoreCase)))
			{
				return FString();
			}
			Stem = Candidate;
		}
		return Stem.IsEmpty() ? FString() : TEXT("M_") + Stem;
	}

	struct FPackingSelection
	{
		bool bHasORM = false;
		bool bHasSeparate = false;
		bool bHasShared = false;

		void Add(const FMaterialTextureRule& Rule)
		{
			bHasORM |= Rule.Packing == EChannelPackingType::ORM;
			bHasSeparate |= Rule.Packing == EChannelPackingType::None;
			bHasShared |= !Rule.Packing.IsSet();
		}

		EChannelPackingType Resolve(EChannelPackingType Requested) const
		{
			// A mismatch requires confirmation before the suggested mode can be used.
			if (Requested != EChannelPackingType::Auto && !IsMismatch(Requested))
			{
				return Requested;
			}
			return bHasORM ? EChannelPackingType::ORM : EChannelPackingType::None;
		}

		bool IsMismatch(EChannelPackingType Requested) const
		{
			return (Requested == EChannelPackingType::None && bHasORM && !bHasSeparate)
				|| (Requested == EChannelPackingType::ORM && bHasSeparate && !bHasORM);
		}

		FString GetHint(EChannelPackingType Requested) const
		{
			if (!bHasORM && !bHasSeparate)
			{
				return bHasShared ? TEXT("Either mode works") : TEXT("No matching maps");
			}
			if (IsMismatch(Requested))
			{
				return bHasORM ? TEXT("Use ORM or Auto") : TEXT("Use None or Auto");
			}
			const bool bUseORM = Resolve(Requested) == EChannelPackingType::ORM;
			if (bHasORM && bHasSeparate)
			{
				return bUseORM ? TEXT("Mixed: using ORM") : TEXT("Mixed: skipping ORM");
			}
			return bUseORM ? TEXT("Using ORM") : TEXT("Using separate maps");
		}
	};
} // namespace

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

void UQuickMaterialCreationWidget::UpdateSelectionPreview(const TArray<FAssetData>& SelectedAssets)
{
	// Browsing only needs asset metadata. Load textures when the user clicks Create.
	TArray<FMaterialTextureRule> Rules = MakeTextureRules(*this);
	FPackingSelection			 Selection;
	bool						 bHasTextures = false;
	for (const FAssetData& Asset : SelectedAssets)
	{
		if (Asset.IsInstanceOf<UTexture2D>())
		{
			bHasTextures = true;
			if (const FMaterialTextureRule* Rule = MatchTexture(Asset.AssetName.ToString(), Rules))
			{
				Selection.Add(*Rule);
			}
		}
	}
	PackingHint = bHasTextures ? Selection.GetHint(ChannelPackingType) : TEXT("Select textures");
	AutoMaterialName = GetAutoMaterialName(Rules, Selection.Resolve(ChannelPackingType));
	if (AutoMaterialName.IsEmpty() && (Selection.bHasShared || Selection.bHasORM || Selection.bHasSeparate))
	{
		AutoMaterialName = TEXT("Use a custom name");
	}
}

#pragma endregion

#pragma region MaterialGraph

namespace
{
	bool AssignTextures(const TArray<UTexture2D*>& Textures, TArray<FMaterialTextureRule>& Rules, EChannelPackingType Requested, FString& OutAutoName)
	{
		FPackingSelection Selection;
		for (UTexture2D* Texture : Textures)
		{
			FMaterialTextureRule* Rule = MatchTexture(Texture->GetName(), Rules);
			if (!Rule || Rule->Texture)
			{
				const TCHAR* Reason = Rule ? TEXT("input already assigned") : TEXT("unknown name");
				DebugHelper::PrintLog(FString::Printf(TEXT("Skipped %s (%s)."), *Texture->GetPathName(), Reason));
				continue;
			}

			Rule->Texture = Texture;
			Selection.Add(*Rule);
		}

		if (Selection.IsMismatch(Requested))
		{
			const FString Message = Selection.bHasORM
				? TEXT("None would skip the selected packed texture. Use ORM for this material only?")
				: TEXT("ORM would skip the selected separate masks. Use None for this material only?");
			if (DebugHelper::ShowMsgDialog(EAppMsgType::YesNo, Message + TEXT("\n\nChoose No to cancel.")) != EAppReturnType::Yes)
			{
				return false;
			}
		}

		const EChannelPackingType Effective = Selection.Resolve(Requested);
		int32					  MatchedCount = 0;
		for (FMaterialTextureRule& Rule : Rules)
		{
			if (!Rule.Texture)
			{
				continue;
			}
			if (Rule.Packing.IsSet() && Rule.Packing.GetValue() != Effective)
			{
				DebugHelper::PrintLog(FString::Printf(TEXT("Skipped %s (different packing mode)."), *Rule.Texture->GetPathName()));
				Rule.Texture = nullptr;
				continue;
			}
			++MatchedCount;
		}

		if (!MatchedCount)
		{
			DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("No textures match the supported names and channel packing mode."));
			return false;
		}

		if (MatchedCount < Textures.Num())
		{
			DebugHelper::ShowNotifyInfo(FString::Printf(TEXT("Skipped %d texture(s). See the Output Log for details."), Textures.Num() - MatchedCount));
		}
		OutAutoName = GetAutoMaterialName(Rules, Effective);
		return true;
	}

	bool ConfirmTextureChanges(const TArray<FMaterialTextureRule>& Rules)
	{
		FString Changes;
		for (const FMaterialTextureRule& Rule : Rules)
		{
			if (Rule.NeedsTextureUpdate())
			{
				Changes += FString::Printf(TEXT("\n%s -> %s"), *Rule.Texture->GetPathName(), Rule.Compression.GetValue() == TC_Normalmap ? TEXT("Normalmap") : TEXT("Masks"));
			}
		}

		// These settings affect every material that uses the source textures.
		return Changes.IsEmpty() || DebugHelper::ShowMsgDialog(EAppMsgType::YesNo, TEXT("Disable sRGB and update compression on these source textures? This affects other materials too.\n") + Changes + TEXT("\n\nChoose No to cancel material creation.")) == EAppReturnType::Yes;
	}

	bool ConnectTextureSamples(UMaterial* Material, const TArray<FMaterialTextureRule>& Rules)
	{
		TMap<UMaterialExpressionTextureSample*, TextureCompressionSettings> PendingUpdates;
		int32																NodeY = -300;
		for (const FMaterialTextureRule& Rule : Rules)
		{
			if (!Rule.Texture)
			{
				continue;
			}

			UMaterialExpressionTextureSample* Sample = Cast<UMaterialExpressionTextureSample>(UMaterialEditingLibrary::CreateMaterialExpressionEx(
				Material, nullptr, UMaterialExpressionTextureSample::StaticClass(), Rule.Texture, -500, NodeY
			));
			NodeY += 300;
			for (const FChannelConnection& Connection : Rule.Connections)
			{
				if (!Sample || !UMaterialEditingLibrary::ConnectMaterialProperty(Sample, Connection.Output, Connection.Input))
				{
					DebugHelper::PrintLog(FString::Printf(TEXT("Failed to connect %s."), *Rule.Texture->GetPathName()));
					return false;
				}
			}
			if (Rule.NeedsTextureUpdate())
			{
				PendingUpdates.Add(Sample, Rule.Compression.GetValue());
			}
		}

		// Only modify shared textures once every connection has succeeded.
		for (const auto& Update : PendingUpdates)
		{
			UTexture* Texture = Update.Key->Texture;
			Texture->Modify();
			Texture->SRGB = false;
			Texture->CompressionSettings = Update.Value;
			Texture->PostEditChange();
			Update.Key->AutoSetSampleType();
		}
		return true;
	}

	bool BuildMaterialGraph(UMaterial* Material, const TArray<FMaterialTextureRule>& Rules)
	{
		const FScopedTransaction Transaction(NSLOCTEXT("SuperManager", "BuildMaterialGraph", "Build Material from Textures"));
		Material->Modify();

		// Keep the original nodes and root connections intact for rollback.
		FMaterialExpressionCollection& Graph = Material->GetExpressionCollection();
		FMaterialExpressionCollection  PreviousGraph = MoveTemp(Graph);
		Graph = FMaterialExpressionCollection();
		TMap<FExpressionInput*, FExpressionInput> PreviousInputs;
		for (int32 Index = 0; Index < MP_MAX; ++Index)
		{
			if (FExpressionInput* Input = Material->GetExpressionInputForProperty(static_cast<EMaterialProperty>(Index)))
			{
				PreviousInputs.Add(Input, *Input);
				*Input = FExpressionInput();
			}
		}

		if (!ConnectTextureSamples(Material, Rules))
		{
			Graph = MoveTemp(PreviousGraph);
			for (const auto& Entry : PreviousInputs)
			{
				*Entry.Key = Entry.Value;
			}
			return false;
		}

		Material->BuildEditorParameterList();
		UMaterialEditingLibrary::RecompileMaterial(Material);
		return true;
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

	const TArray<FAssetData> SelectedAssets = UEditorUtilityLibrary::GetSelectedAssetData();
	TArray<UTexture2D*>		 SelectedTextures;
	FString					 MaterialFolderPath;
	if (!ProcessSelectedData(SelectedAssets, SelectedTextures, MaterialFolderPath))
	{
		return;
	}

	// Resolve each click independently so Auto follows the current selection.
	TArray<FMaterialTextureRule> Rules = MakeTextureRules(*this);
	FString						 SuggestedName;
	if (!AssignTextures(SelectedTextures, Rules, ChannelPackingType, SuggestedName))
	{
		return;
	}

	const FString& ResolvedMaterialName = bCustomMaterialName ? MaterialName : SuggestedName;
	if (ResolvedMaterialName.IsEmpty())
	{
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, TEXT("Could not infer a single material name. Select textures from one set or enable Custom Material Name."));
		return;
	}

	const FString MaterialPath = MaterialFolderPath / ResolvedMaterialName;
	UMaterial*	  Material = nullptr;
	if (!ResolveMaterialTarget(MaterialPath, Material) || !ConfirmTextureChanges(Rules))
	{
		return;
	}

	const bool bOverwrite = Material != nullptr;
	if (!bOverwrite)
	{
		Material = Cast<UMaterial>(FAssetToolsModule::GetModule().Get().CreateAsset(
			ResolvedMaterialName, MaterialFolderPath, UMaterial::StaticClass(), NewObject<UMaterialFactoryNew>()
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

	const bool bBuilt = BuildMaterialGraph(Material, Rules);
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

bool UQuickMaterialCreationWidget::ProcessSelectedData(const TArray<FAssetData>& SelectedAssets, TArray<UTexture2D*>& OutTextures, FString& OutFolderPath) const
{
	OutTextures.Reset(SelectedAssets.Num());
	int32 SkippedCount = 0;
	for (const FAssetData& AssetData : SelectedAssets)
	{
		if (!AssetData.IsInstanceOf<UTexture2D>())
		{
			++SkippedCount;
			continue;
		}

		UTexture2D* Texture = Cast<UTexture2D>(AssetData.GetAsset());
		if (!Texture)
		{
			DebugHelper::PrintLog(FString::Printf(TEXT("Could not load texture %s."), *AssetData.GetObjectPathString()));
			continue;
		}

		if (OutTextures.IsEmpty())
		{
			OutFolderPath = AssetData.PackagePath.ToString();
		}
		OutTextures.Add(Texture);
	}

	const FString SkippedMessage = FString::Printf(TEXT("Skipped %d asset(s) that are not Texture2D."), SkippedCount);
	if (OutTextures.IsEmpty())
	{
		FString Message = SkippedCount == SelectedAssets.Num()
			? TEXT("Select at least one Texture2D in the Content Browser.")
			: TEXT("Could not load any of the selected textures.");
		if (SkippedCount > 0)
		{
			Message += TEXT("\n") + SkippedMessage;
		}
		DebugHelper::ShowMsgDialog(EAppMsgType::Ok, Message);
		return false;
	}

	if (SkippedCount > 0)
	{
		DebugHelper::ShowNotifyInfo(SkippedMessage);
	}
	return true;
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
