// Fill out your copyright notice in the Description page of Project Settings.

#include "AssetActions/QuickAssetAction.h"

#include "AssetRegistry/IAssetRegistry.h"
#include "AssetToolsModule.h"
#include "DebugHeader.h"
#include "EditorAssetLibrary.h"
#include "EditorUtilityLibrary.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialFunctionInterface.h"
#include "Materials/MaterialInstanceConstant.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystem.h"
#include "ObjectTools.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundWave.h"
#include "UObject/ObjectRedirector.h"
#include "WidgetBlueprint.h"

void UQuickAssetAction::DuplicateAssets(int32 NumOfDuplicates)
{
	if (NumOfDuplicates <= 0)
	{
		ShowMsgDialog(EAppMsgType::Ok, TEXT("Enter a number greater than zero."));
		return;
	}

	const TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	if (SelectedAssetsData.IsEmpty())
	{
		ShowNotifyInfo(TEXT("Select assets to duplicate."));
		return;
	}

	TArray<UObject*> DuplicatedAssets;
	for (const FAssetData& SelectedAssetData : SelectedAssetsData)
	{
		UObject* SourceAsset = SelectedAssetData.GetAsset();
		if (!SourceAsset)
		{
			PrintLog(FString::Printf(
				TEXT("Could not load %s for duplication."),
				*SelectedAssetData.GetObjectPathString()));
			continue;
		}

		const FString BasePath = FPaths::Combine(
			SelectedAssetData.PackagePath.ToString(), SelectedAssetData.AssetName.ToString());

		// Skip suffixes that are already in use from earlier runs.
		int64 NextSuffix = 1;
		for (int32 CopyIndex = 0; CopyIndex < NumOfDuplicates; ++CopyIndex)
		{
			FString DestinationPath;
			do
			{
				DestinationPath = FString::Printf(TEXT("%s_%lld"), *BasePath, NextSuffix++);
			} while (UEditorAssetLibrary::DoesAssetExist(DestinationPath));

			if (UObject* Duplicate = UEditorAssetLibrary::DuplicateLoadedAsset(SourceAsset, DestinationPath))
			{
				DuplicatedAssets.Add(Duplicate);
			}
			else
			{
				PrintLog(FString::Printf(TEXT("Could not duplicate %s to %s."), *BasePath, *DestinationPath));
			}
		}
	}

	if (DuplicatedAssets.IsEmpty())
	{
		ShowNotifyInfo(TEXT("No copies were created. See the Output Log for details."));
		return;
	}

	// Save all copies in one batch after duplication.
	if (!UEditorAssetLibrary::SaveLoadedAssets(DuplicatedAssets, false))
	{
		ShowNotifyInfo(FString::Printf(
			TEXT("Created %d duplicates, but saving was incomplete. See the Output Log for details."),
			DuplicatedAssets.Num()));
		return;
	}

	const int64 RequestedCount = static_cast<int64>(SelectedAssetsData.Num()) * NumOfDuplicates;
	if (DuplicatedAssets.Num() < RequestedCount)
	{
		ShowNotifyInfo(FString::Printf(
			TEXT("Saved %d of %lld requested copies. See the Output Log for details."),
			DuplicatedAssets.Num(), RequestedCount));
		return;
	}

	ShowNotifyInfo(FString::Printf(TEXT("Saved %d duplicates."), DuplicatedAssets.Num()));
}

void UQuickAssetAction::AddPrefixes()
{
	static const TMap<const UClass*, FString> PrefixMap = {
		{ UBlueprint::StaticClass(), TEXT("BP_") },
		{ UStaticMesh::StaticClass(), TEXT("SM_") },
		{ UMaterial::StaticClass(), TEXT("M_") },
		{ UMaterialInstanceConstant::StaticClass(), TEXT("MI_") },
		{ UMaterialFunctionInterface::StaticClass(), TEXT("MF_") },
		{ UParticleSystem::StaticClass(), TEXT("PS_") },
		{ USoundCue::StaticClass(), TEXT("SC_") },
		{ USoundWave::StaticClass(), TEXT("SW_") },
		{ UTexture::StaticClass(), TEXT("T_") },
		{ UTexture2D::StaticClass(), TEXT("T_") },
		{ UWidgetBlueprint::StaticClass(), TEXT("WBP_") },
		{ USkeletalMesh::StaticClass(), TEXT("SK_") },
		{ UNiagaraSystem::StaticClass(), TEXT("NS_") },
		{ UNiagaraEmitter::StaticClass(), TEXT("NE_") },
	};

	const TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	uint32 RenamedCount = 0;

	for (const FAssetData& SelectedAssetData : SelectedAssetsData)
	{
		const UClass* AssetClass = SelectedAssetData.GetClass(EResolveClass::Yes);
		const FString* Prefix = PrefixMap.Find(AssetClass);

		// Use the nearest mapped base class. BP_ is reserved for plain Blueprint assets.
		for (const UClass* BaseClass = AssetClass ? AssetClass->GetSuperClass() : nullptr;
			 !Prefix && BaseClass && BaseClass != UBlueprint::StaticClass();
			 BaseClass = BaseClass->GetSuperClass())
		{
			Prefix = PrefixMap.Find(BaseClass);
		}

		if (!Prefix)
		{
			continue;
		}

		const FString AssetName = SelectedAssetData.AssetName.ToString();
		FString BaseName = AssetName;
		if (AssetClass->IsChildOf(UMaterialInstanceConstant::StaticClass()))
		{
			// Both M_Wood_Inst and MI_M_Wood_Inst become MI_Wood.
			BaseName.RemoveFromStart(*Prefix);
			BaseName.RemoveFromStart(TEXT("M_"));
			BaseName.RemoveFromEnd(TEXT("_Inst"));
		}
		else if (AssetName.StartsWith(*Prefix))
		{
			continue;
		}

		const FString NewAssetName = *Prefix + BaseName;
		if (BaseName.IsEmpty() || NewAssetName.Equals(AssetName, ESearchCase::IgnoreCase))
		{
			continue;
		}

		const FString SourceAssetPath = SelectedAssetData.GetSoftObjectPath().ToString();
		const FString NewAssetPath = FPaths::Combine(SelectedAssetData.PackagePath.ToString(), NewAssetName);
		if (UEditorAssetLibrary::DoesAssetExist(NewAssetPath))
		{
			PrintLog(FString::Printf(TEXT("Skipped %s: %s already exists."), *SourceAssetPath, *NewAssetPath));
			continue;
		}

		if (UEditorAssetLibrary::RenameAsset(SourceAssetPath, NewAssetPath))
		{
			++RenamedCount;
		}
		else
		{
			PrintLog(FString::Printf(TEXT("Failed to rename %s to %s."), *SourceAssetPath, *NewAssetPath));
		}
	}

	if (RenamedCount > 0)
	{
		ShowNotifyInfo(FString::Printf(TEXT("Added prefixes to %d asset(s)."), RenamedCount));
	}
}

void UQuickAssetAction::RemoveUnusedAssets()
{
	const TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	if (SelectedAssetsData.IsEmpty())
	{
		return;
	}

	const IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	if (AssetRegistry.IsGathering())
	{
		ShowNotifyInfo(TEXT("Asset discovery is still running. Try again when it finishes."));
		return;
	}

	// Resolve references that still point to an asset's old path before checking usage.
	FixUpRedirectors();

	TArray<UObject*> AssetsToDelete;
	for (const FAssetData& SelectedAssetData : SelectedAssetsData)
	{
		// Leave maps and redirectors out of unused-asset cleanup.
		if (!SelectedAssetData.IsUAsset()
			|| SelectedAssetData.IsRedirector()
			|| SelectedAssetData.AssetClassPath == UWorld::StaticClass()->GetClassPathName())
		{
			continue;
		}

		TArray<FAssetIdentifier> Referencers;
		// A failed lookup leaves the asset's reference status unknown.
		if (!AssetRegistry.GetReferencers(FAssetIdentifier(SelectedAssetData.PackageName), Referencers)
			|| !Referencers.IsEmpty())
		{
			continue;
		}

		if (UObject* Asset = SelectedAssetData.GetAsset())
		{
			AssetsToDelete.Add(Asset);
		}
	}

	if (AssetsToDelete.IsEmpty())
	{
		ShowNotifyInfo(TEXT("No selected assets were eligible for deletion."));
		return;
	}

	const int32 DeletedCount = ObjectTools::DeleteObjects(AssetsToDelete, true);
	if (DeletedCount > 0)
	{
		ShowNotifyInfo(FString::Printf(TEXT("Deleted %d asset(s)."), DeletedCount));
	}
}

void UQuickAssetAction::FixUpRedirectors()
{
	FARFilter Filter;
	Filter.PackagePaths.Add(FName(TEXT("/Game")));
	Filter.ClassPaths.Add(UObjectRedirector::StaticClass()->GetClassPathName());
	Filter.bRecursivePaths = true;

	TArray<FAssetData> RedirectorAssets;
	if (!IAssetRegistry::GetChecked().GetAssets(Filter, RedirectorAssets))
	{
		return;
	}

	TArray<UObjectRedirector*> Redirectors;
	Redirectors.Reserve(RedirectorAssets.Num());
	for (const FAssetData& RedirectorAsset : RedirectorAssets)
	{
		if (UObjectRedirector* Redirector = Cast<UObjectRedirector>(RedirectorAsset.GetAsset()))
		{
			Redirectors.Add(Redirector);
		}
	}

	if (!Redirectors.IsEmpty())
	{
		// Let the editor update references and apply the project's deletion settings.
		FAssetToolsModule::GetModule().Get().FixupReferencers(
			Redirectors, true, ERedirectFixupMode::PromptForDeletingRedirectors);
	}
}
