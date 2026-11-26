// Fill out your copyright notice in the Description page of Project Settings.


#include "AssetActions/QuickAssetAction.h"
#include "DebugHeader.h"
#include "EditorUtilityLibrary.h"
#include "EditorAssetLibrary.h"
#include "Engine/Blueprint.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialFunctionInterface.h"
#include "Materials/MaterialInstanceConstant.h"
#include "NiagaraEmitter.h"
#include "NiagaraSystem.h"
#include "Particles/ParticleSystem.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundWave.h"
#include "WidgetBlueprint.h"


void UQuickAssetAction::DuplicateAssets(int32 NumOfDuplicates)
{
	if (NumOfDuplicates <= 0)
	{
		ShowMsgDialog(EAppMsgType::Ok, TEXT("Please enter a VALID number"));
		return;
	}

	TArray<FAssetData> SelectedAssetsData = UEditorUtilityLibrary::GetSelectedAssetData();
	uint32			   Counter = 0;

	for (const FAssetData& SelectedAssetData : SelectedAssetsData)
	{
		for (int32 i = 0; i < NumOfDuplicates; i++)
		{
			const FString SourceAssetPath = SelectedAssetData.ObjectPath.ToString();
			const FString NewDuplicatedAssetName = SelectedAssetData.AssetName.ToString() + TEXT("_") + FString::FromInt(i + 1);
			const FString NewPathName = FPaths::Combine(SelectedAssetData.PackagePath.ToString(), NewDuplicatedAssetName);
		
			if (UEditorAssetLibrary::DuplicateAsset(SourceAssetPath, NewPathName))
			{
				UEditorAssetLibrary::SaveAsset(NewPathName, false);
				++Counter;
			}
		}
	}

	if (Counter > 0)
	{
		ShowNotifyInfo(TEXT("Successfully duplicated " + FString::FromInt(Counter) + " files"));
	}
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

		// Use the nearest mapped base class, but reserve BP_ for plain Blueprint assets.
		for (const UClass* BaseClass = AssetClass ? AssetClass->GetSuperClass() : nullptr;
			 !Prefix && BaseClass && BaseClass != UBlueprint::StaticClass();
			 BaseClass = BaseClass->GetSuperClass())
		{
			Prefix = PrefixMap.Find(BaseClass);
		}

		const FString AssetName = SelectedAssetData.AssetName.ToString();
		if (!Prefix || AssetName.StartsWith(*Prefix))
		{
			continue;
		}

		const FString SourceAssetPath = SelectedAssetData.GetSoftObjectPath().ToString();
		const FString NewAssetPath = FPaths::Combine(SelectedAssetData.PackagePath.ToString(), *Prefix + AssetName);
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
